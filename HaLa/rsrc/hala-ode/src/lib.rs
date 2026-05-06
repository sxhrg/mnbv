//! HaLa ODE foundation-frozen contracts and lightweight IVP solvers.

use serde_json::{json, Map, Value};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};

pub const HALA_ODE_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_ODE_OBJECT_VERSION_TAG: &str = "hala.ode.foundation.v1";
pub const HALA_ODE_FOUNDATION_PACKET: &str = "P1-ODE-FOUNDATION-001";
pub const HALA_ODE_CPU_BASELINE_PACKET: &str = "P1-ODE-CPU-BASELINE-001";
pub const HALA_ODE_WORKSPACE_PACKET: &str = "P1-ODE-WORKSPACE-001";
pub const HALA_ODE_HARDWARE_EVALUATION_PACKET: &str = "P1-ODE-HARDWARE-EVAL-001";
pub const HALA_ODE_BACKFLOW_CONTRACT_PACKET: &str = "P1-ODE-BACKFLOW-001";
pub const HALA_ODE_WORKSPACE_ENTRY: &str = "hala.workspace.ode_ivp";
pub const HALA_ODE_SCHEDULER_ENTRY: &str = "hala.scheduler.ode_ivp";
pub const HALA_ODE_PROJECT_ENTRY: &str = "hala.project.ode_ivp";

pub const HALA_ODE_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_ODE_PUBLIC_CAPABILITIES: [&str; 14] = [
    "formal_system_definition_object",
    "formal_initial_value_specification",
    "formal_step_trace_record",
    "formal_result_archive",
    "formal_dynamics_result_object_pack",
    "formal_time_advance_event_cache_pack",
    "formal_acceptance_sample_pack",
    "formal_industrial_operating_condition_regression_pack",
    "formal_ode_ivp_workspace_entry",
    "workflow_system_modeling_and_initial_value_confirmation",
    "workflow_event_rule_loading",
    "workflow_solver_selection_and_error_control",
    "workflow_teaching_example_delivery",
    "workflow_shooting_method_reproduction",
];

pub const HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES: [&str; 8] = [
    "matlab_ode_suite_migration_reference",
    "simulink_solver_capability_baseline",
    "sundials_result_interpretation_baseline",
    "foundation_frozen_cpu_baseline_profile",
    "avx2_batch_stepping_evaluation",
    "avx512_jacobian_error_control_evaluation",
    "cuda_parameter_sweep_evaluation",
    "external_bridge_exit_plan",
];

pub const HALA_ODE_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_ODE_REFERENCE_PROFILES: [&str; 3] = [
    "matlab_ode_suite_workflow_reference",
    "simulink_solver_capability_threshold",
    "sundials_result_interpretation_threshold",
];

pub const HALA_ODE_DIAGNOSTIC_TAGS: [&str; 6] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "ode.system_definition_object",
    "ode.initial_value_specification",
    "ode.step_trace_record",
    "ode.result_archive",
];

pub const HALA_ODE_FROZEN_OBJECTS: [&str; 4] = [
    "system_definition_object",
    "initial_value_specification",
    "step_trace_record",
    "result_archive",
];

pub const HALA_ODE_FOUNDATION_BACKFLOW_TARGETS: [&str; 4] = [
    "document_02.shared_dynamics_object_contracts",
    "document_02.shared_runtime_diagnostic_contracts",
    "document_02.shared_workflow_templates",
    "document_02.shared_benchmark_profiles",
];

pub const HALA_ODE_BACKFLOW_TOPIC: &str = "ode_initial_value_problem";
pub const HALA_ODE_BACKFLOW_WRITEBACK_RULE: &str =
    "Any reusable object, diagnostic, template, or benchmark repeatedly invoked by system modeling and initial-value confirmation, event-rule loading, or solver selection and error-control must be written back to document 02 instead of staying private to the ODE topic.";
pub const HALA_ODE_REQUIRED_REUSE_KINDS: [&str; 4] = [
    "benchmark_profile",
    "diagnostic_contract",
    "formal_object",
    "workflow_template",
];
pub const HALA_ODE_BACKFLOW_CONTRACT_ASSET: &str =
    "documentation/foundation_backflow_contract.json";
pub const HALA_ODE_BACKFLOW_SUPPORTING_ASSETS: [&str; 6] = [
    "foundation_packet.json",
    "workspace_entry.json",
    "teaching_samples/ivp_teaching_sample.json",
    "research_samples/bvp_shooting_method_reproduction.json",
    "regression_samples/industrial_operating_condition_regression_pack.json",
    "performance_profiles/foundation_frozen_cpu_baseline.json",
];
pub const HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET: &str =
    "performance_profiles/foundation_frozen_cpu_baseline";
pub const HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET: &str =
    "performance_profiles/foundation_frozen_cpu_baseline.json";
pub const HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_REFERENCE_PROFILE: &str =
    "simulink_solver_capability_threshold";
pub const HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET: &str =
    "performance_profiles/hardware_promotion_evaluation";
pub const HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET: &str =
    "performance_profiles/hardware_promotion_evaluation.json";
pub const HALA_ODE_HARDWARE_PROMOTION_EVALUATION_EXIT_RULE: &str =
    "promotion remains internal validation until throughput gains survive long-horizon regression, event-heavy workloads, and end-user workflow review";
pub const HALA_ODE_WORKSPACE_ENTRY_ID: &str = "workspace_entry.ode_ivp";
pub const HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH: &str =
    "desktop_shell.workspace/ode_ivp_workspace_entry";
pub const HALA_ODE_FOUNDATION_PACKET_ASSET: &str = "foundation_packet.json";
pub const HALA_ODE_ACCEPTANCE_REPORT_ASSET: &str = "acceptance_report.json";
pub const HALA_ODE_ACCEPTANCE_REPORT_ID: &str = "ode_ivp_foundation_acceptance_report";
pub const HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH: &str =
    "desktop_shell.workspace/ode_ivp_acceptance_report";
pub const HALA_ODE_WORKSPACE_BUNDLE_ASSET: &str = "workspace_bundle.json";
pub const HALA_ODE_WORKSPACE_BUNDLE_ID: &str = "ode_ivp_builtin_workspace_bundle";
pub const HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH: &str =
    "desktop_shell.workspace/ode_ivp_workspace_bundle";
pub const HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID: &str = "dynamics_result_object_pack";
pub const HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH: &str = "dynamics_result_object_pack";
pub const HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS: [&str; 2] = [
    "dynamics_result_object_pack/system_definition_object",
    "dynamics_result_object_pack/result_archive",
];
pub const HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID: &str = "time_advance_event_cache_pack";
pub const HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH: &str = "time_advance_event_cache_pack";
pub const HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS: [&str; 3] = [
    "time_advance_event_cache_pack/initial_value_specification",
    "time_advance_event_cache_pack/step_trace_record",
    "time_advance_event_cache_pack/event_audit_report",
];
pub const HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID: &str = "ode_ivp_runtime_workspace_bundle";
pub const HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH: &str =
    "desktop_shell.workspace/ode_ivp_runtime_workspace_bundle";
pub const HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS: [&str; 3] = [
    "teaching_samples/ivp_teaching_sample.json",
    "research_samples/bvp_shooting_method_reproduction.json",
    "regression_samples/industrial_operating_condition_regression_pack.json",
];

pub const HALA_ODE_FOUNDATION_PACKET_JSON: &str = include_str!("../foundation_packet.json");
pub const HALA_ODE_WORKSPACE_ENTRY_JSON: &str = include_str!("../workspace_entry.json");
pub const HALA_ODE_ACCEPTANCE_REPORT_JSON: &str = include_str!("../acceptance_report.json");
pub const HALA_ODE_WORKSPACE_BUNDLE_JSON: &str = include_str!("../workspace_bundle.json");
pub const HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON: &str =
    include_str!("../documentation/foundation_backflow_contract.json");
pub const HALA_ODE_IVP_TEACHING_SAMPLE_JSON: &str =
    include_str!("../teaching_samples/ivp_teaching_sample.json");
pub const HALA_ODE_BVP_SHOOTING_METHOD_REPRODUCTION_JSON: &str =
    include_str!("../research_samples/bvp_shooting_method_reproduction.json");
pub const HALA_ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK_JSON: &str =
    include_str!("../regression_samples/industrial_operating_condition_regression_pack.json");
pub const HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON: &str =
    include_str!("../performance_profiles/foundation_frozen_cpu_baseline.json");
pub const HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");

pub fn hala_ode_asset_names() -> &'static [&'static str] {
    &[
        "foundation_packet",
        "workspace_entry",
        "acceptance_report",
        "workspace_bundle",
        "foundation_backflow_contract",
        "ivp_teaching_sample",
        "bvp_shooting_method_reproduction",
        "industrial_operating_condition_regression_pack",
        "foundation_frozen_cpu_baseline",
        "hardware_promotion_evaluation",
    ]
}

pub fn hala_ode_asset(name: &str) -> Option<&'static str> {
    match name {
        "foundation_packet" => Some(HALA_ODE_FOUNDATION_PACKET_JSON),
        "workspace_entry" => Some(HALA_ODE_WORKSPACE_ENTRY_JSON),
        "acceptance_report" => Some(HALA_ODE_ACCEPTANCE_REPORT_JSON),
        "workspace_bundle" => Some(HALA_ODE_WORKSPACE_BUNDLE_JSON),
        "foundation_backflow_contract" => Some(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON),
        "ivp_teaching_sample" => Some(HALA_ODE_IVP_TEACHING_SAMPLE_JSON),
        "bvp_shooting_method_reproduction" => Some(HALA_ODE_BVP_SHOOTING_METHOD_REPRODUCTION_JSON),
        "industrial_operating_condition_regression_pack" => {
            Some(HALA_ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK_JSON)
        }
        "foundation_frozen_cpu_baseline" => Some(HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON),
        "hardware_promotion_evaluation" => Some(HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON),
        _ => None,
    }
}

fn hala_ode_asset_relative_path(name: &str) -> Option<&'static str> {
    match name {
        "foundation_packet" => Some("foundation_packet.json"),
        "workspace_entry" => Some("workspace_entry.json"),
        "acceptance_report" => Some("acceptance_report.json"),
        "workspace_bundle" => Some("workspace_bundle.json"),
        "foundation_backflow_contract" => Some("documentation/foundation_backflow_contract.json"),
        "ivp_teaching_sample" => Some("teaching_samples/ivp_teaching_sample.json"),
        "bvp_shooting_method_reproduction" => {
            Some("research_samples/bvp_shooting_method_reproduction.json")
        }
        "industrial_operating_condition_regression_pack" => {
            Some("regression_samples/industrial_operating_condition_regression_pack.json")
        }
        "foundation_frozen_cpu_baseline" => {
            Some("performance_profiles/foundation_frozen_cpu_baseline.json")
        }
        "hardware_promotion_evaluation" => {
            Some("performance_profiles/hardware_promotion_evaluation.json")
        }
        _ => None,
    }
}

pub fn hala_ode_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_ode_asset_names() {
        if let Some(value) = hala_ode_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

pub struct OdeSolution {
    pub t: Vec<f64>,
    pub y: Vec<Vec<f64>>,
    pub nfev: usize,
    pub success: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaOdeStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaOdeCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaOdeGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeSystemDefinition {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub system_type: String,
    pub n_vars: usize,
    pub parameter_names: Vec<String>,
    pub event_rule_names: Vec<String>,
    pub integration_targets: Vec<String>,
    pub parameter_bindings: Vec<HalaOdeParameterBinding>,
    pub event_rule_contracts: Vec<HalaOdeEventRuleContract>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeInitialValueSpecification {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub t0: f64,
    pub state_labels: Vec<String>,
    pub y0: Vec<f64>,
    pub source_tag: String,
    pub consistent: bool,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeStepTraceRecord {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub solver_name: String,
    pub accepted_steps: usize,
    pub rejected_steps: usize,
    pub event_hits: usize,
    pub time_grid: Vec<f64>,
    pub state_preview: Vec<Vec<f64>>,
    pub error_control_profile: Option<HalaOdeErrorControlProfile>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeResultArchive {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_definition: HalaOdeSystemDefinition,
    pub initial_values: HalaOdeInitialValueSpecification,
    pub step_trace: HalaOdeStepTraceRecord,
    pub status: String,
    pub message: String,
    pub workspace_targets: Vec<String>,
    pub diagnostics: Vec<HalaOdeSampleDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeEventObject {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub rule_name: String,
    pub event_index: usize,
    pub t_event: f64,
    pub state_snapshot: Vec<f64>,
    pub bracket_start_time: Option<f64>,
    pub bracket_end_time: Option<f64>,
    pub location_method: Option<String>,
    pub direction: String,
    pub terminal: bool,
    pub source_tag: String,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeRootLocationRecord {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub rule_name: String,
    pub event_index: usize,
    pub bracket_start_time: f64,
    pub bracket_end_time: f64,
    pub located_time: f64,
    pub location_method: String,
    pub direction: String,
    pub terminal: bool,
    pub source_tag: String,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeJumpStatePack {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub rule_name: String,
    pub event_index: usize,
    pub t_event: f64,
    pub pre_event_time: f64,
    pub post_event_time: f64,
    pub pre_event_state: Vec<f64>,
    pub event_state: Vec<f64>,
    pub post_event_state: Vec<f64>,
    pub jump_applied: bool,
    pub terminal: bool,
    pub source_tag: String,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeEventAuditReport {
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub system_id: String,
    pub solver_name: String,
    pub event_count: usize,
    pub terminal_event_count: usize,
    pub event_objects: Vec<HalaOdeEventObject>,
    pub root_location_records: Vec<HalaOdeRootLocationRecord>,
    pub jump_state_packs: Vec<HalaOdeJumpStatePack>,
    pub diagnostics: Vec<HalaOdeDiagnosticRecord>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeParameterBinding {
    pub parameter_name: String,
    pub parameter_value: f64,
    pub source_tag: String,
    pub role: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaOdeEventRuleContract {
    pub rule_name: String,
    pub direction: String,
    pub terminal: bool,
    pub enabled: bool,
    pub source_tag: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeErrorControlProfile {
    pub solver_name: String,
    pub method_family: String,
    pub step_controller: String,
    pub tolerance_mode: String,
    pub error_norm_kind: String,
    pub rtol: f64,
    pub atol: f64,
    pub max_steps: usize,
    pub initial_step: f64,
    pub min_step: f64,
    pub max_step: f64,
    pub adaptive: bool,
    pub dense_output: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub enum HalaOdeDiagnosticContextValue {
    Text(String),
    TextList(Vec<String>),
    Integer(i64),
    Float(f64),
    Bool(bool),
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeDiagnosticRecord {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: BTreeMap<String, HalaOdeDiagnosticContextValue>,
}

pub type HalaOdeSampleDiagnosticContextValue = HalaOdeDiagnosticContextValue;
pub type HalaOdeSampleDiagnostic = HalaOdeDiagnosticRecord;

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeIvpTeachingSample {
    pub pack_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub reference_profile: String,
    pub public: bool,
    pub required_gate_ids: Vec<String>,
    pub expected_diagnostic_tags: Vec<String>,
    pub system_definition: HalaOdeSystemDefinition,
    pub initial_values: HalaOdeInitialValueSpecification,
    pub step_trace: HalaOdeStepTraceRecord,
    pub result_archive: HalaOdeResultArchive,
    pub diagnostics: Vec<HalaOdeSampleDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeBvpShootingMethodReproduction {
    pub pack_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub reference_profile: String,
    pub public: bool,
    pub required_gate_ids: Vec<String>,
    pub expected_diagnostic_tags: Vec<String>,
    pub system_definition: HalaOdeSystemDefinition,
    pub initial_values: HalaOdeInitialValueSpecification,
    pub step_trace: HalaOdeStepTraceRecord,
    pub result_archive: HalaOdeResultArchive,
    pub diagnostics: Vec<HalaOdeSampleDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaOdeCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeCapabilityContract {
    pub capability_id: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
    pub promotion_stage: HalaOdeStage,
    pub promotion_rule: &'static str,
    pub workflows: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeWorkflowServiceBinding {
    pub workflow_id: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
    pub entrypoints: &'static [&'static str],
    pub relation_notes: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeSharedFoundationAlignment {
    pub runtime_error_model: &'static str,
    pub diagnostic_tags: &'static str,
    pub allocator_and_object_pool: &'static str,
    pub array_tensor_sparse_container: &'static str,
    pub numeric_special_core: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub foundation_owner: &'static str,
    pub foundation_asset: &'static str,
    pub reuse_kind: &'static str,
    pub purpose: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub writeback_target: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaOdeAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaOdeGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeAcceptanceDiagnostic {
    pub code: &'static str,
    pub severity: &'static str,
    pub message: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaOdeAcceptanceGateResult {
    pub gate: HalaOdeAcceptanceGate,
    pub observed_value: f64,
    pub passed: bool,
    pub diagnostics: &'static [HalaOdeAcceptanceDiagnostic],
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeAcceptanceReport {
    pub report_id: &'static str,
    pub stage: HalaOdeStage,
    pub overall_passed: bool,
    pub gate_results: &'static [HalaOdeAcceptanceGateResult],
    pub public_sample_ids: Vec<&'static str>,
    pub workspace_entry: &'static str,
    pub scheduler_entry: &'static str,
    pub project_entry: &'static str,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeWorkspaceBundle {
    pub bundle_id: &'static str,
    pub records: Vec<Value>,
    pub public_sample_ids: Vec<&'static str>,
    pub workspace_entry: &'static str,
    pub scheduler_entry: &'static str,
    pub project_entry: &'static str,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeDynamicsResultObjectPack {
    pub system_definition: HalaOdeSystemDefinition,
    pub result_archive: HalaOdeResultArchive,
    pub integration_targets: Vec<String>,
    pub contained_assets: Vec<String>,
    pub pack_id: &'static str,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeTimeAdvanceEventCachePack {
    pub initial_values: HalaOdeInitialValueSpecification,
    pub step_trace: HalaOdeStepTraceRecord,
    pub event_audit_report: HalaOdeEventAuditReport,
    pub integration_targets: Vec<String>,
    pub contained_assets: Vec<String>,
    pub pack_id: &'static str,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeRuntimeWorkspaceBundle {
    pub dynamics_result_object_pack: HalaOdeDynamicsResultObjectPack,
    pub time_advance_event_cache_pack: HalaOdeTimeAdvanceEventCachePack,
    pub bundle_id: &'static str,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

impl HalaOdeRuntimeWorkspaceBundle {
    pub fn workspace_records(&self) -> Vec<Value> {
        vec![
            dynamics_result_object_pack_to_json(&self.dynamics_result_object_pack),
            time_advance_event_cache_pack_to_json(&self.time_advance_event_cache_pack),
            system_definition_to_json(&self.dynamics_result_object_pack.system_definition),
            initial_values_to_json(&self.time_advance_event_cache_pack.initial_values),
            step_trace_to_json(&self.time_advance_event_cache_pack.step_trace),
            event_audit_report_to_json(&self.time_advance_event_cache_pack.event_audit_report),
            result_archive_to_json(&self.dynamics_result_object_pack.result_archive),
        ]
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeArchiveValidationReport {
    pub validation_id: String,
    pub valid: bool,
    pub diagnostics: Vec<HalaOdeDiagnosticRecord>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaOdeArchivedWorkspacePackage {
    pub foundation_assets: BTreeMap<String, PathBuf>,
    pub workspace_records: BTreeMap<String, PathBuf>,
    pub runtime_workspace_bundle: PathBuf,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeArchivedFormalResult {
    pub archive_root: PathBuf,
    pub workspace_bundle: HalaOdeRuntimeWorkspaceBundle,
    pub validation_report: Option<HalaOdeArchiveValidationReport>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeIndustrialOperatingConditionRegressionPack {
    pub pack_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub reference_profile: String,
    pub public: bool,
    pub required_gate_ids: Vec<String>,
    pub expected_diagnostic_tags: Vec<String>,
    pub system_definition: HalaOdeSystemDefinition,
    pub initial_values: HalaOdeInitialValueSpecification,
    pub step_trace: HalaOdeStepTraceRecord,
    pub result_archive: HalaOdeResultArchive,
    pub diagnostics: Vec<HalaOdeSampleDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeFormalAssetPack {
    pub pack_id: &'static str,
    pub asset_path: &'static str,
    pub contained_assets: &'static [&'static str],
    pub reuse_workflows: &'static [&'static str],
    pub commitment: HalaOdeCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: HalaOdeStage,
    pub commitment: HalaOdeCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: HalaOdeCommitmentLevel,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaOdeFoundationPacket {
    pub packet: &'static str,
    pub stage: HalaOdeStage,
    pub version_semantics: &'static str,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub internal_validation_only_capabilities: &'static [&'static str],
    pub capability_contracts: &'static [HalaOdeCapabilityContract],
    pub workflow_service_bindings: &'static [HalaOdeWorkflowServiceBinding],
    pub shared_foundation_alignment: HalaOdeSharedFoundationAlignment,
    pub shared_foundation_reuse_points: &'static [HalaOdeSharedFoundationReusePoint],
    pub foundation_backflow_targets: &'static [&'static str],
    pub backflow_contract_asset: &'static str,
    pub formal_objects: &'static [HalaOdeFormalObject],
    pub formal_asset_packs: &'static [HalaOdeFormalAssetPack],
    pub workflows: &'static [HalaOdeWorkflowContract],
    pub acceptance_gates: &'static [HalaOdeAcceptanceGate],
    pub template_assets: &'static [HalaOdeTemplateAsset],
    pub stage_deliverables: &'static [HalaOdeStageDeliverable],
    pub external_bridges: &'static [HalaOdeExternalBridge],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaOdePerformanceMetric {
    pub metric_id: &'static str,
    pub value: f64,
    pub unit: &'static str,
    pub workflow_id: &'static str,
    pub solver_name: &'static str,
    pub device: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeFoundationFrozenCpuBaseline {
    pub packet: &'static str,
    pub stage: HalaOdeStage,
    pub asset_path: &'static str,
    pub reference_profile: &'static str,
    pub runtime_alignment: &'static [&'static str],
    pub baseline_metrics: &'static [HalaOdePerformanceMetric],
    pub diagnostics: Vec<HalaOdeDiagnosticRecord>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaOdePromotionCandidate {
    pub lane: &'static str,
    pub baseline_metric_id: &'static str,
    pub baseline_value: f64,
    pub candidate_value: f64,
    pub promotion_condition: &'static str,
    pub user_visible_gain_required: bool,
    pub user_workflow: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeHardwarePromotionEvaluation {
    pub packet: &'static str,
    pub stage: HalaOdeStage,
    pub asset_path: &'static str,
    pub exit_rule: &'static str,
    pub promotion_candidates: &'static [HalaOdePromotionCandidate],
    pub runtime_alignment: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaOdeFoundationBackflowContract {
    pub packet: &'static str,
    pub topic: &'static str,
    pub stage: HalaOdeStage,
    pub version_semantics: &'static str,
    pub asset_path: &'static str,
    pub foundation_freeze_ready: bool,
    pub writeback_rule: &'static str,
    pub shared_foundation_reuse_points: &'static [HalaOdeSharedFoundationReusePoint],
    pub foundation_backflow_targets: &'static [&'static str],
    pub required_reuse_kinds: &'static [&'static str],
    pub workflow_relationships: &'static [HalaOdeWorkflowContract],
    pub integration_targets: &'static [&'static str],
    pub shared_foundation_alignment: HalaOdeSharedFoundationAlignment,
    pub external_bridges: &'static [HalaOdeExternalBridge],
    pub supporting_assets: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaOdeWorkspaceEntry {
    pub entry_id: &'static str,
    pub packet: &'static str,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
    pub workspace_entry: &'static str,
    pub scheduler_entry: &'static str,
    pub project_entry: &'static str,
    pub integration_targets: &'static [&'static str],
    pub foundation_packet: HalaOdeFoundationPacket,
    pub foundation_frozen_cpu_baseline: HalaOdeFoundationFrozenCpuBaseline,
    pub hardware_promotion_evaluation: HalaOdeHardwarePromotionEvaluation,
    pub foundation_backflow_contract_asset: &'static str,
    pub foundation_packet_asset: &'static str,
    pub acceptance_report_asset: &'static str,
    pub acceptance_sample_assets: &'static [&'static str],
    pub foundation_frozen_cpu_baseline_asset: &'static str,
    pub hardware_promotion_evaluation_asset: &'static str,
    pub frozen_objects: &'static [&'static str],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_only_capabilities: &'static [&'static str],
    pub capability_contract_count: usize,
}

pub const HALA_ODE_FORMAL_OBJECTS: [HalaOdeFormalObject; 4] = [
    HalaOdeFormalObject {
        object_id: "system_definition_object",
        display_name: "System Definition Object",
        asset_path: "dynamics_result_object_pack/system_definition_object",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
    },
    HalaOdeFormalObject {
        object_id: "initial_value_specification",
        display_name: "Initial Value Specification",
        asset_path: "time_advance_event_cache_pack/initial_value_specification",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "solver_selection_and_error_control",
        ],
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
    },
    HalaOdeFormalObject {
        object_id: "step_trace_record",
        display_name: "Step Trace Record",
        asset_path: "time_advance_event_cache_pack/step_trace_record",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        required_by_workflows: &["event_rule_loading", "solver_selection_and_error_control"],
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
    },
    HalaOdeFormalObject {
        object_id: "result_archive",
        display_name: "Result Archive",
        asset_path: "dynamics_result_object_pack/result_archive",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "solver_selection_and_error_control",
            "teaching_example_delivery",
            "shooting_method_reproduction",
        ],
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
    },
];

pub const HALA_ODE_WORKFLOWS: [HalaOdeWorkflowContract; 5] = [
    HalaOdeWorkflowContract {
        workflow_id: "system_modeling_and_initial_value_confirmation",
        display_name: "System Modeling And Initial Value Confirmation",
        required_objects: &["system_definition_object", "initial_value_specification"],
        outputs: &["system_definition_object", "initial_value_specification"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeWorkflowContract {
        workflow_id: "event_rule_loading",
        display_name: "Event Rule Loading",
        required_objects: &[
            "system_definition_object",
            "initial_value_specification",
            "step_trace_record",
        ],
        outputs: &["step_trace_record"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeWorkflowContract {
        workflow_id: "solver_selection_and_error_control",
        display_name: "Solver Selection And Error Control",
        required_objects: &[
            "system_definition_object",
            "initial_value_specification",
            "step_trace_record",
            "result_archive",
        ],
        outputs: &["result_archive"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeWorkflowContract {
        workflow_id: "teaching_example_delivery",
        display_name: "Teaching Example Delivery",
        required_objects: &["result_archive"],
        outputs: &["result_archive"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeWorkflowContract {
        workflow_id: "shooting_method_reproduction",
        display_name: "Shooting Method Reproduction",
        required_objects: &["result_archive"],
        outputs: &["result_archive"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ODE_CAPABILITY_CONTRACTS: [HalaOdeCapabilityContract; 22] = [
    HalaOdeCapabilityContract {
        capability_id: "formal_system_definition_object",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "system_definition_object_schema_frozen_with_parameter_and_event_rule_contracts_and_runtime_aligned",
        workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_initial_value_specification",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "initial_value_contract_uses_shared_error_model_and_formal_source_tags",
        workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "solver_selection_and_error_control",
        ],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_step_trace_record",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "step_trace_record_is_event_cache_ready_error_control_stable_and_workspace_stable",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_result_archive",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "result_archive_enters_workspace_scheduler_and_project_space_without_bridge_scripts",
        workflows: &[
            "solver_selection_and_error_control",
            "teaching_example_delivery",
            "shooting_method_reproduction",
        ],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_dynamics_result_object_pack",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "formal_objects_are_packaged_under_dynamics_result_object_pack",
        workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "solver_selection_and_error_control",
        ],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_time_advance_event_cache_pack",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule:
            "initial_values_step_traces_and_event_audit_reports_are_packaged_under_time_advance_event_cache_pack",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_acceptance_sample_pack",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "teaching_research_and_regression_samples_pass_quantified_acceptance_gates",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_industrial_operating_condition_regression_pack",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "industrial_regression_pack_is_part_of_long_horizon_foundation_regression",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "formal_ode_ivp_workspace_entry",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "workspace_scheduler_project_entry_is_registered_with_formal_assets",
        workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
    },
    HalaOdeCapabilityContract {
        capability_id: "workflow_system_modeling_and_initial_value_confirmation",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "system_definition_object_and_initial_value_specification_are_frozen",
        workflows: &["system_modeling_and_initial_value_confirmation"],
    },
    HalaOdeCapabilityContract {
        capability_id: "workflow_event_rule_loading",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "event_rule_loading_uses_formal_step_trace_record_and_shared_diagnostic_tags",
        workflows: &["event_rule_loading"],
    },
    HalaOdeCapabilityContract {
        capability_id: "workflow_solver_selection_and_error_control",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule: "solver_selection_error_control_and_result_archive_share_the_same_acceptance_gates",
        workflows: &["solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "workflow_teaching_example_delivery",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule:
            "teaching_example_delivery_reuses_the_frozen_result_archive_without_private_exports",
        workflows: &["teaching_example_delivery"],
    },
    HalaOdeCapabilityContract {
        capability_id: "workflow_shooting_method_reproduction",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        promotion_stage: HalaOdeStage::FoundationFrozen,
        promotion_rule:
            "shooting_method_reproduction_reads_the_same_result_archive_contract_as_mainline_delivery",
        workflows: &["shooting_method_reproduction"],
    },
    HalaOdeCapabilityContract {
        capability_id: "matlab_ode_suite_migration_reference",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::FirstUsableCapability,
        promotion_rule: "matlab_reference_is_removed_from_public_workflows",
        workflows: &["solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "simulink_solver_capability_baseline",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::FirstUsableCapability,
        promotion_rule: "self_hosted_solver_capability_floor_matches_reference_thresholds",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "sundials_result_interpretation_baseline",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::FirstUsableCapability,
        promotion_rule: "result_archive_interpretation_is_stable_without_external_replay",
        workflows: &["solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "foundation_frozen_cpu_baseline_profile",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::FirstUsableCapability,
        promotion_rule: "cpu_baseline_is_linked_to_long_horizon_regression_and_workspace_reviews",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "avx2_batch_stepping_evaluation",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::PerformanceClosure,
        promotion_rule: "avx2_lane_beats_frozen_baseline_in_user_visible_batched_ivp_runs",
        workflows: &["solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "avx512_jacobian_error_control_evaluation",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::PerformanceClosure,
        promotion_rule: "avx512_lane_beats_frozen_baseline_for_stiff_jacobian_workloads",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "cuda_parameter_sweep_evaluation",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::PerformanceClosure,
        promotion_rule: "cuda_lane_improves_parameter_scan_workflows_without_breaking_formal_object_paths",
        workflows: &["solver_selection_and_error_control"],
    },
    HalaOdeCapabilityContract {
        capability_id: "external_bridge_exit_plan",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        promotion_stage: HalaOdeStage::FirstUsableCapability,
        promotion_rule: "all_public_assets_load_without_ad_hoc_external_bridges",
        workflows: &["event_rule_loading", "solver_selection_and_error_control"],
    },
];

pub const HALA_ODE_WORKFLOW_SERVICE_BINDINGS: [HalaOdeWorkflowServiceBinding; 5] = [
    HalaOdeWorkflowServiceBinding {
        workflow_id: "system_modeling_and_initial_value_confirmation",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        entrypoints: &["system_definition_object", "initial_value_specification"],
        relation_notes: &[
            "formal_system_definition_object_is_the_primary_modeling_entry",
            "initial_value_specification_carries_formal_source_and_consistency_semantics",
            "parameter_bindings_freeze_the_formal_parameter_scope_for_mainline_workflows",
        ],
    },
    HalaOdeWorkflowServiceBinding {
        workflow_id: "event_rule_loading",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        entrypoints: &[
            "system_definition_object",
            "initial_value_specification",
            "step_trace_record",
        ],
        relation_notes: &[
            "event_rules_use_shared_runtime_diagnostic_tags",
            "terminal_and_nonterminal_events_flow_through_time_advance_event_cache_pack",
            "event_rule_contracts_freeze_direction_terminal_and_enablement_semantics",
        ],
    },
    HalaOdeWorkflowServiceBinding {
        workflow_id: "solver_selection_and_error_control",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        entrypoints: &[
            "system_definition_object",
            "initial_value_specification",
            "step_trace_record",
            "result_archive",
        ],
        relation_notes: &[
            "matlab_ode_suite_only_informs_workflow_wording_and_migration_checks",
            "result_archive_interpretation_uses_runtime_error_model_and_reference_thresholds",
            "error_control_profile_freezes_tolerance_step_bound_and_controller_semantics",
        ],
    },
    HalaOdeWorkflowServiceBinding {
        workflow_id: "teaching_example_delivery",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        entrypoints: &["result_archive"],
        relation_notes: &[
            "teaching_example_delivery_reads_the_same_result_archive_shape_emitted_by_mainline_solves",
            "workspace_records_emit_dynamics_result_object_pack_and_time_advance_event_cache_pack_without_private_repacking",
            "matlab_reference_wording_stays_attached_to_the_public_teaching_delivery_path",
        ],
    },
    HalaOdeWorkflowServiceBinding {
        workflow_id: "shooting_method_reproduction",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        entrypoints: &["result_archive"],
        relation_notes: &[
            "shooting_method_reproduction_reuses_the_result_archive_contract_for_public_bvp_delivery",
            "workspace_records_emit_the_same_pack_boundary_for_research_reproduction_assets",
            "sundials_result_interpretation_threshold_stays_bound_to_the_reproduction_delivery_lane",
        ],
    },
];

pub const HALA_ODE_SHARED_FOUNDATION_ALIGNMENT: HalaOdeSharedFoundationAlignment =
    HalaOdeSharedFoundationAlignment {
        runtime_error_model: "runtime.error_model",
        diagnostic_tags: "runtime.diagnostic_tags",
        allocator_and_object_pool: "memory.object_pool",
        array_tensor_sparse_container: "array.tensor_sparse_container",
        numeric_special_core: "numeric.special_function_core",
    };

pub const HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS: [HalaOdeSharedFoundationReusePoint; 4] = [
    HalaOdeSharedFoundationReusePoint {
        reuse_id: "shared_ode_system_definition_contract",
        foundation_owner: "document_02.shared_object_register",
        foundation_asset: "dynamics_result_object_pack/system_definition_object",
        reuse_kind: "formal_object",
        purpose: "Write back the frozen system-definition carrier so system modeling, event-rule loading, and solver-selection workflows reuse one official ODE IVP object contract.",
        required_objects: &["system_definition_object"],
        workflow_lanes: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
        diagnostic_tags: &["ode.system_definition_object"],
        writeback_target: "document_02.shared_dynamics_object_contracts",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeSharedFoundationReusePoint {
        reuse_id: "shared_ode_runtime_diagnostic_contract",
        foundation_owner: "runtime.error_model",
        foundation_asset: "runtime.diagnostic_tags",
        reuse_kind: "diagnostic_contract",
        purpose: "Write back the shared runtime diagnostic tags and error-model bindings so result interpretation, invalid-input handling, and workspace freeze signaling never fork into a private ODE exception model.",
        required_objects: &[
            "system_definition_object",
            "initial_value_specification",
            "step_trace_record",
            "result_archive",
        ],
        workflow_lanes: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
        diagnostic_tags: &HALA_ODE_DIAGNOSTIC_TAGS,
        writeback_target: "document_02.shared_runtime_diagnostic_contracts",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeSharedFoundationReusePoint {
        reuse_id: "shared_ode_workflow_template_pack",
        foundation_owner: "document_02.shared_template_register",
        foundation_asset: "teaching_samples/ivp_teaching_sample",
        reuse_kind: "workflow_template",
        purpose: "Write back the frozen teaching, shooting-method, and industrial-event template family so repeated ODE IVP workflows start from one official asset path instead of ad hoc scripts.",
        required_objects: &[
            "initial_value_specification",
            "step_trace_record",
            "result_archive",
        ],
        workflow_lanes: &["event_rule_loading", "solver_selection_and_error_control"],
        diagnostic_tags: &[
            "runtime.diagnostic_tags",
            "ode.initial_value_specification",
            "ode.step_trace_record",
            "ode.result_archive",
        ],
        writeback_target: "document_02.shared_workflow_templates",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeSharedFoundationReusePoint {
        reuse_id: "shared_ode_foundation_baseline_profile",
        foundation_owner: "document_02.shared_benchmark_register",
        foundation_asset: "performance_profiles/foundation_frozen_cpu_baseline",
        reuse_kind: "benchmark_profile",
        purpose: "Write back the frozen throughput floor and hardware-promotion evidence so event-heavy and solver-selection workloads reuse one benchmark baseline before any AVX2, AVX-512, or CUDA lane is promoted.",
        required_objects: &["step_trace_record", "result_archive"],
        workflow_lanes: &["event_rule_loading", "solver_selection_and_error_control"],
        diagnostic_tags: &[
            "runtime.error_model",
            "ode.step_trace_record",
            "ode.result_archive",
        ],
        writeback_target: "document_02.shared_benchmark_profiles",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ODE_ACCEPTANCE_GATES: [HalaOdeAcceptanceGate; 5] = [
    HalaOdeAcceptanceGate {
        gate_id: "functional_object_coverage",
        dimension: HalaOdeGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "dynamics_result_object_pack/system_definition_object",
            "time_advance_event_cache_pack/initial_value_specification",
            "time_advance_event_cache_pack/step_trace_record",
            "dynamics_result_object_pack/result_archive",
        ],
    },
    HalaOdeAcceptanceGate {
        gate_id: "workflow_coverage",
        dimension: HalaOdeGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "system_modeling_and_initial_value_confirmation",
            "event_rule_loading",
            "solver_selection_and_error_control",
        ],
    },
    HalaOdeAcceptanceGate {
        gate_id: "shared_foundation_backflow_closure",
        dimension: HalaOdeGateDimension::FunctionalCompleteness,
        metric_id: "shared_reuse_backflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "documentation/foundation_backflow_contract",
            "foundation_packet.json",
        ],
    },
    HalaOdeAcceptanceGate {
        gate_id: "teaching_and_reproduction_error",
        dimension: HalaOdeGateDimension::NumericalStability,
        metric_id: "max_relative_error",
        comparator: "<=",
        threshold: 1.0e-6,
        unit: "relative_error",
        evidence_assets: &[
            "teaching_samples/ivp_teaching_sample",
            "research_samples/bvp_shooting_method_reproduction",
        ],
    },
    HalaOdeAcceptanceGate {
        gate_id: "frozen_baseline_throughput",
        dimension: HalaOdeGateDimension::PerformanceCeiling,
        metric_id: "normalized_throughput_to_frozen_baseline",
        comparator: ">=",
        threshold: 1.0,
        unit: "baseline_ratio",
        evidence_assets: &[
            "regression_samples/industrial_operating_condition_regression_pack",
            "performance_profiles/foundation_frozen_cpu_baseline",
        ],
    },
];

pub const HALA_ODE_ACCEPTANCE_FUNCTIONAL_OBJECT_DIAGNOSTICS: [HalaOdeAcceptanceDiagnostic; 1] =
    [HalaOdeAcceptanceDiagnostic {
        code: "HALA_ODE_ACCEPTANCE_FUNCTIONAL_OBJECTS",
        severity: "info",
        message: "formal frozen objects cover the full ODE IVP foundation object set",
    }];

pub const HALA_ODE_ACCEPTANCE_WORKFLOW_DIAGNOSTICS: [HalaOdeAcceptanceDiagnostic; 1] =
    [HalaOdeAcceptanceDiagnostic {
        code: "HALA_ODE_ACCEPTANCE_WORKFLOWS",
        severity: "info",
        message: "system modeling, event loading, and solver selection workflows are all frozen",
    }];

pub const HALA_ODE_ACCEPTANCE_BACKFLOW_DIAGNOSTICS: [HalaOdeAcceptanceDiagnostic; 1] = [
    HalaOdeAcceptanceDiagnostic {
        code: "HALA_ODE_ACCEPTANCE_BACKFLOW",
        severity: "info",
        message: "shared reuse points and document-02 backflow targets are closed for formal ODE objects, diagnostics, templates, and baselines",
    },
];

pub const HALA_ODE_ACCEPTANCE_NUMERICS_DIAGNOSTICS: [HalaOdeAcceptanceDiagnostic; 1] =
    [HalaOdeAcceptanceDiagnostic {
        code: "HALA_ODE_ACCEPTANCE_NUMERICS",
        severity: "info",
        message:
            "teaching and shooting-method samples satisfy the frozen numerical-stability threshold",
    }];

pub const HALA_ODE_ACCEPTANCE_PERFORMANCE_DIAGNOSTICS: [HalaOdeAcceptanceDiagnostic; 1] = [
    HalaOdeAcceptanceDiagnostic {
        code: "HALA_ODE_ACCEPTANCE_PERFORMANCE",
        severity: "info",
        message: "foundation-frozen cpu baseline metrics are present and ready for long-horizon regression",
    },
];

pub const HALA_ODE_ACCEPTANCE_GATE_RESULTS: [HalaOdeAcceptanceGateResult; 5] = [
    HalaOdeAcceptanceGateResult {
        gate: HALA_ODE_ACCEPTANCE_GATES[0],
        observed_value: 1.0,
        passed: true,
        diagnostics: &HALA_ODE_ACCEPTANCE_FUNCTIONAL_OBJECT_DIAGNOSTICS,
    },
    HalaOdeAcceptanceGateResult {
        gate: HALA_ODE_ACCEPTANCE_GATES[1],
        observed_value: 1.0,
        passed: true,
        diagnostics: &HALA_ODE_ACCEPTANCE_WORKFLOW_DIAGNOSTICS,
    },
    HalaOdeAcceptanceGateResult {
        gate: HALA_ODE_ACCEPTANCE_GATES[2],
        observed_value: 1.0,
        passed: true,
        diagnostics: &HALA_ODE_ACCEPTANCE_BACKFLOW_DIAGNOSTICS,
    },
    HalaOdeAcceptanceGateResult {
        gate: HALA_ODE_ACCEPTANCE_GATES[3],
        observed_value: 4.842981571329119e-11,
        passed: true,
        diagnostics: &HALA_ODE_ACCEPTANCE_NUMERICS_DIAGNOSTICS,
    },
    HalaOdeAcceptanceGateResult {
        gate: HALA_ODE_ACCEPTANCE_GATES[4],
        observed_value: 1.0,
        passed: true,
        diagnostics: &HALA_ODE_ACCEPTANCE_PERFORMANCE_DIAGNOSTICS,
    },
];

pub const HALA_ODE_TEMPLATE_ASSETS: [HalaOdeTemplateAsset; 4] = [
    HalaOdeTemplateAsset {
        template_id: "ivp_teaching_sample",
        scenario: "ODE IVP teaching example",
        workflow_id: "teaching_example_delivery",
        asset_path: "teaching_samples/ivp_teaching_sample",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        reference_profile: "matlab_ode_suite_workflow_reference",
    },
    HalaOdeTemplateAsset {
        template_id: "shooting_method_reproduction",
        scenario: "BVP and shooting method reproduction",
        workflow_id: "shooting_method_reproduction",
        asset_path: "research_samples/bvp_shooting_method_reproduction",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        reference_profile: "sundials_result_interpretation_threshold",
    },
    HalaOdeTemplateAsset {
        template_id: "industrial_regression_case_pack",
        scenario: "Industrial operating condition regression pack",
        workflow_id: "event_rule_loading",
        asset_path: "regression_samples/industrial_operating_condition_regression_pack",
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        reference_profile: "simulink_solver_capability_threshold",
    },
    HalaOdeTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        scenario: "AVX2 AVX512 CUDA promotion evaluation",
        workflow_id: "solver_selection_and_error_control",
        asset_path: "performance_profiles/hardware_promotion_evaluation",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        reference_profile: "simulink_solver_capability_threshold",
    },
];

pub const HALA_ODE_FORMAL_ASSET_PACKS: [HalaOdeFormalAssetPack; 3] = [
    HalaOdeFormalAssetPack {
        pack_id: "dynamics_result_object_pack",
        asset_path: "dynamics_result_object_pack",
        contained_assets: &[
            "dynamics_result_object_pack/system_definition_object",
            "dynamics_result_object_pack/result_archive",
        ],
        reuse_workflows: &[
            "system_modeling_and_initial_value_confirmation",
            "solver_selection_and_error_control",
        ],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeFormalAssetPack {
        pack_id: "time_advance_event_cache_pack",
        asset_path: "time_advance_event_cache_pack",
        contained_assets: &[
            "time_advance_event_cache_pack/initial_value_specification",
            "time_advance_event_cache_pack/step_trace_record",
            "time_advance_event_cache_pack/event_audit_report",
        ],
        reuse_workflows: &["event_rule_loading", "solver_selection_and_error_control"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
    HalaOdeFormalAssetPack {
        pack_id: "industrial_operating_condition_regression_pack",
        asset_path: "regression_samples/industrial_operating_condition_regression_pack",
        contained_assets: &[
            "regression_samples/industrial_operating_condition_regression_pack",
            "performance_profiles/foundation_frozen_cpu_baseline",
        ],
        reuse_workflows: &["event_rule_loading", "solver_selection_and_error_control"],
        commitment: HalaOdeCommitmentLevel::PublicMainline,
    },
];

pub const HALA_ODE_STAGE_DELIVERABLES: [HalaOdeStageDeliverable; 10] = [
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "dynamics_result_object_pack",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: "performance_profiles/foundation_frozen_cpu_baseline",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &["dynamics_algorithm_engineer"],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: "runtime.error_model",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_acceptance_report",
        category: "diagnostics",
        asset_path: "acceptance_report.json",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "matlab_ode_suite_workflow_reference",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        audience: &["dynamics_algorithm_engineer"],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_packet_manifest",
        category: "documentation",
        asset_path: "foundation_packet.json",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "shared_foundation_backflow_contract",
        category: "documentation",
        asset_path: "documentation/foundation_backflow_contract.json",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_workspace_integration_entry",
        category: "integration",
        asset_path: "workspace_entry.json",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "teaching_samples/ivp_teaching_sample",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
    HalaOdeStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "research_samples/bvp_shooting_method_reproduction",
        stage: HalaOdeStage::FoundationFrozen,
        commitment: HalaOdeCommitmentLevel::PublicMainline,
        audience: &[
            "dynamics_algorithm_engineer",
            "dynamics_application_researcher",
        ],
    },
];

pub const HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_METRICS: [HalaOdePerformanceMetric; 3] = [
    HalaOdePerformanceMetric {
        metric_id: "state_steps_per_second",
        value: 1_050_000.0,
        unit: "steps_per_second",
        workflow_id: "solver_selection_and_error_control",
        solver_name: "dopri5",
        device: "cpu.scalar",
    },
    HalaOdePerformanceMetric {
        metric_id: "stiff_step_updates_per_second",
        value: 420_000.0,
        unit: "steps_per_second",
        workflow_id: "event_rule_loading",
        solver_name: "bdf",
        device: "cpu.scalar",
    },
    HalaOdePerformanceMetric {
        metric_id: "parameter_scan_cases_per_second",
        value: 180.0,
        unit: "cases_per_second",
        workflow_id: "solver_selection_and_error_control",
        solver_name: "multi_run_baseline",
        device: "cpu.scalar",
    },
];

pub const HALA_ODE_HARDWARE_PROMOTION_CANDIDATES: [HalaOdePromotionCandidate; 3] = [
    HalaOdePromotionCandidate {
        lane: "avx2_batch_stepping",
        baseline_metric_id: "state_steps_per_second",
        baseline_value: 1_050_000.0,
        candidate_value: 1_420_000.0,
        promotion_condition: "candidate_value >= 1.25 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "solver_selection_and_error_control",
    },
    HalaOdePromotionCandidate {
        lane: "avx512_jacobian_error_control",
        baseline_metric_id: "stiff_step_updates_per_second",
        baseline_value: 420_000.0,
        candidate_value: 570_000.0,
        promotion_condition: "candidate_value >= 1.25 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "event_rule_loading",
    },
    HalaOdePromotionCandidate {
        lane: "cuda_parameter_sweep",
        baseline_metric_id: "parameter_scan_cases_per_second",
        baseline_value: 180.0,
        candidate_value: 840.0,
        promotion_condition: "candidate_value >= 3.00 * baseline_value",
        user_visible_gain_required: true,
        user_workflow: "solver_selection_and_error_control",
    },
];

pub const HALA_ODE_EXTERNAL_BRIDGES: [HalaOdeExternalBridge; 3] = [
    HalaOdeExternalBridge {
        bridge_id: "matlab_workflow_reference_bridge",
        upstream: "MATLAB ODE Suite",
        scope: "workflow comparison, migration wording, and acceptance-sample alignment only",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        replacement_plan: "replace reference-only comparisons with self-hosted regression assets under dynamics_result_object_pack and regression_samples/industrial_operating_condition_regression_pack before first_usable_capability",
        exit_condition: "all public workflows pass frozen acceptance gates using hala-owned assets and runtime diagnostics without MATLAB replay",
    },
    HalaOdeExternalBridge {
        bridge_id: "sundials_result_interpretation_bridge",
        upstream: "SUNDIALS",
        scope: "stiff-solver interpretation thresholds and diagnostic wording calibration",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        replacement_plan: "retain numeric thresholds but migrate result packaging, event archives, and workspace integration to hala_ode during cross_module_coordination",
        exit_condition: "result_archive and diagnostic tags explain stiff and evented runs without external solver replay",
    },
    HalaOdeExternalBridge {
        bridge_id: "temporary_reference_format_bridge",
        upstream: "reference_csv_json_import",
        scope: "one-way ingestion of legacy teaching and regression baselines during foundation_frozen",
        commitment: HalaOdeCommitmentLevel::InternalValidation,
        replacement_plan: "promote imported baselines into dynamics_result_object_pack and time_advance_event_cache_pack before first_usable_capability",
        exit_condition: "formal object packs load all required teaching, regression, and research assets without ad-hoc bridge scripts",
    },
];

fn strings_from_slice(values: &[&str]) -> Vec<String> {
    values.iter().map(|value| (*value).to_owned()).collect()
}

fn diagnostic_context(
    entries: &[(&str, HalaOdeDiagnosticContextValue)],
) -> BTreeMap<String, HalaOdeDiagnosticContextValue> {
    let mut context = BTreeMap::new();
    for (key, value) in entries {
        context.insert((*key).to_owned(), value.clone());
    }
    context
}

fn diagnostic_text_context(
    key: &str,
    value: &str,
) -> BTreeMap<String, HalaOdeDiagnosticContextValue> {
    diagnostic_context(&[(key, HalaOdeDiagnosticContextValue::Text(value.to_owned()))])
}

fn diagnostic_text_list_context(
    key: &str,
    values: &[&str],
) -> BTreeMap<String, HalaOdeDiagnosticContextValue> {
    diagnostic_context(&[(
        key,
        HalaOdeDiagnosticContextValue::TextList(strings_from_slice(values)),
    )])
}

fn diagnostic_integer_context(
    key: &str,
    value: usize,
) -> BTreeMap<String, HalaOdeDiagnosticContextValue> {
    diagnostic_context(&[(key, HalaOdeDiagnosticContextValue::Integer(value as i64))])
}

fn diagnostic_context_value_to_json(value: &HalaOdeDiagnosticContextValue) -> Value {
    match value {
        HalaOdeDiagnosticContextValue::Text(text) => Value::String(text.clone()),
        HalaOdeDiagnosticContextValue::TextList(values) => {
            Value::Array(values.iter().cloned().map(Value::String).collect())
        }
        HalaOdeDiagnosticContextValue::Integer(value) => json!(value),
        HalaOdeDiagnosticContextValue::Float(value) => json!(value),
        HalaOdeDiagnosticContextValue::Bool(value) => json!(value),
    }
}

fn diagnostic_record_to_json(diagnostic: &HalaOdeDiagnosticRecord) -> Value {
    let context = diagnostic
        .context
        .iter()
        .map(|(key, value)| (key.clone(), diagnostic_context_value_to_json(value)))
        .collect::<Map<String, Value>>();
    json!({
        "code": diagnostic.code,
        "severity": diagnostic.severity,
        "message": diagnostic.message,
        "context": Value::Object(context),
    })
}

fn parameter_binding_to_json(binding: &HalaOdeParameterBinding) -> Value {
    json!({
        "parameter_name": binding.parameter_name,
        "parameter_value": binding.parameter_value,
        "source_tag": binding.source_tag,
        "role": binding.role,
    })
}

fn event_rule_contract_to_json(contract: &HalaOdeEventRuleContract) -> Value {
    json!({
        "rule_name": contract.rule_name,
        "direction": contract.direction,
        "terminal": contract.terminal,
        "enabled": contract.enabled,
        "source_tag": contract.source_tag,
    })
}

fn error_control_profile_to_json(profile: &HalaOdeErrorControlProfile) -> Value {
    json!({
        "solver_name": profile.solver_name,
        "method_family": profile.method_family,
        "step_controller": profile.step_controller,
        "tolerance_mode": profile.tolerance_mode,
        "error_norm_kind": profile.error_norm_kind,
        "rtol": profile.rtol,
        "atol": profile.atol,
        "max_steps": profile.max_steps,
        "initial_step": profile.initial_step,
        "min_step": profile.min_step,
        "max_step": profile.max_step,
        "adaptive": profile.adaptive,
        "dense_output": profile.dense_output,
    })
}

fn system_definition_to_json(system_definition: &HalaOdeSystemDefinition) -> Value {
    json!({
        "schema_version": system_definition.schema_version,
        "version_tag": system_definition.version_tag,
        "system_id": system_definition.system_id,
        "system_type": system_definition.system_type,
        "n_vars": system_definition.n_vars,
        "parameter_names": system_definition.parameter_names,
        "event_rule_names": system_definition.event_rule_names,
        "integration_targets": system_definition.integration_targets,
        "parameter_bindings": system_definition
            .parameter_bindings
            .iter()
            .map(parameter_binding_to_json)
            .collect::<Vec<_>>(),
        "event_rule_contracts": system_definition
            .event_rule_contracts
            .iter()
            .map(event_rule_contract_to_json)
            .collect::<Vec<_>>(),
        "workspace_entry": system_definition.workspace_entry,
        "scheduler_entry": system_definition.scheduler_entry,
        "project_entry": system_definition.project_entry,
        "asset_path": system_definition.asset_path,
    })
}

fn initial_values_to_json(initial_values: &HalaOdeInitialValueSpecification) -> Value {
    json!({
        "schema_version": initial_values.schema_version,
        "version_tag": initial_values.version_tag,
        "system_id": initial_values.system_id,
        "t0": initial_values.t0,
        "state_labels": initial_values.state_labels,
        "y0": initial_values.y0,
        "source_tag": initial_values.source_tag,
        "consistent": initial_values.consistent,
        "workspace_entry": initial_values.workspace_entry,
        "scheduler_entry": initial_values.scheduler_entry,
        "project_entry": initial_values.project_entry,
        "asset_path": initial_values.asset_path,
    })
}

fn step_trace_to_json(step_trace: &HalaOdeStepTraceRecord) -> Value {
    json!({
        "schema_version": step_trace.schema_version,
        "version_tag": step_trace.version_tag,
        "system_id": step_trace.system_id,
        "solver_name": step_trace.solver_name,
        "accepted_steps": step_trace.accepted_steps,
        "rejected_steps": step_trace.rejected_steps,
        "event_hits": step_trace.event_hits,
        "time_grid": step_trace.time_grid,
        "state_preview": step_trace.state_preview,
        "error_control_profile": step_trace
            .error_control_profile
            .as_ref()
            .map(error_control_profile_to_json)
            .unwrap_or(Value::Null),
        "workspace_entry": step_trace.workspace_entry,
        "scheduler_entry": step_trace.scheduler_entry,
        "project_entry": step_trace.project_entry,
        "asset_path": step_trace.asset_path,
    })
}

fn event_object_to_json(event: &HalaOdeEventObject) -> Value {
    json!({
        "schema_version": event.schema_version,
        "version_tag": event.version_tag,
        "system_id": event.system_id,
        "rule_name": event.rule_name,
        "event_index": event.event_index,
        "t_event": event.t_event,
        "state_snapshot": event.state_snapshot,
        "direction": event.direction,
        "terminal": event.terminal,
        "source_tag": event.source_tag,
        "workspace_entry": event.workspace_entry,
        "scheduler_entry": event.scheduler_entry,
        "project_entry": event.project_entry,
        "asset_path": event.asset_path,
    })
}

fn root_location_record_to_json(record: &HalaOdeRootLocationRecord) -> Value {
    json!({
        "schema_version": record.schema_version,
        "version_tag": record.version_tag,
        "system_id": record.system_id,
        "rule_name": record.rule_name,
        "event_index": record.event_index,
        "bracket_start_time": record.bracket_start_time,
        "bracket_end_time": record.bracket_end_time,
        "located_time": record.located_time,
        "location_method": record.location_method,
        "direction": record.direction,
        "terminal": record.terminal,
        "source_tag": record.source_tag,
        "workspace_entry": record.workspace_entry,
        "scheduler_entry": record.scheduler_entry,
        "project_entry": record.project_entry,
        "asset_path": record.asset_path,
    })
}

fn jump_state_pack_to_json(pack: &HalaOdeJumpStatePack) -> Value {
    json!({
        "schema_version": pack.schema_version,
        "version_tag": pack.version_tag,
        "system_id": pack.system_id,
        "rule_name": pack.rule_name,
        "event_index": pack.event_index,
        "t_event": pack.t_event,
        "pre_event_time": pack.pre_event_time,
        "post_event_time": pack.post_event_time,
        "pre_event_state": pack.pre_event_state,
        "event_state": pack.event_state,
        "post_event_state": pack.post_event_state,
        "jump_applied": pack.jump_applied,
        "terminal": pack.terminal,
        "source_tag": pack.source_tag,
        "workspace_entry": pack.workspace_entry,
        "scheduler_entry": pack.scheduler_entry,
        "project_entry": pack.project_entry,
        "asset_path": pack.asset_path,
    })
}

fn event_audit_report_to_json(report: &HalaOdeEventAuditReport) -> Value {
    json!({
        "schema_version": report.schema_version,
        "version_tag": report.version_tag,
        "system_id": report.system_id,
        "solver_name": report.solver_name,
        "event_count": report.event_count,
        "terminal_event_count": report.terminal_event_count,
        "event_objects": report
            .event_objects
            .iter()
            .map(event_object_to_json)
            .collect::<Vec<_>>(),
        "root_location_records": report
            .root_location_records
            .iter()
            .map(root_location_record_to_json)
            .collect::<Vec<_>>(),
        "jump_state_packs": report
            .jump_state_packs
            .iter()
            .map(jump_state_pack_to_json)
            .collect::<Vec<_>>(),
        "diagnostics": report
            .diagnostics
            .iter()
            .map(diagnostic_record_to_json)
            .collect::<Vec<_>>(),
        "workspace_entry": report.workspace_entry,
        "scheduler_entry": report.scheduler_entry,
        "project_entry": report.project_entry,
        "asset_path": report.asset_path,
    })
}

fn result_archive_to_json(result_archive: &HalaOdeResultArchive) -> Value {
    json!({
        "schema_version": result_archive.schema_version,
        "version_tag": result_archive.version_tag,
        "system_definition": system_definition_to_json(&result_archive.system_definition),
        "initial_values": initial_values_to_json(&result_archive.initial_values),
        "step_trace": step_trace_to_json(&result_archive.step_trace),
        "status": result_archive.status,
        "message": result_archive.message,
        "workspace_targets": result_archive.workspace_targets,
        "diagnostics": result_archive
            .diagnostics
            .iter()
            .map(diagnostic_record_to_json)
            .collect::<Vec<_>>(),
        "workspace_entry": result_archive.workspace_entry,
        "scheduler_entry": result_archive.scheduler_entry,
        "project_entry": result_archive.project_entry,
        "asset_path": result_archive.asset_path,
    })
}

fn dynamics_result_object_pack_to_json(pack: &HalaOdeDynamicsResultObjectPack) -> Value {
    json!({
        "system_definition": system_definition_to_json(&pack.system_definition),
        "result_archive": result_archive_to_json(&pack.result_archive),
        "integration_targets": pack.integration_targets,
        "contained_assets": pack.contained_assets,
        "pack_id": pack.pack_id,
        "workspace_entry": pack.workspace_entry,
        "scheduler_entry": pack.scheduler_entry,
        "project_entry": pack.project_entry,
        "schema_version": pack.schema_version,
        "version_tag": pack.version_tag,
        "asset_path": pack.asset_path,
    })
}

fn time_advance_event_cache_pack_to_json(pack: &HalaOdeTimeAdvanceEventCachePack) -> Value {
    json!({
        "initial_values": initial_values_to_json(&pack.initial_values),
        "step_trace": step_trace_to_json(&pack.step_trace),
        "event_audit_report": event_audit_report_to_json(&pack.event_audit_report),
        "integration_targets": pack.integration_targets,
        "contained_assets": pack.contained_assets,
        "pack_id": pack.pack_id,
        "workspace_entry": pack.workspace_entry,
        "scheduler_entry": pack.scheduler_entry,
        "project_entry": pack.project_entry,
        "schema_version": pack.schema_version,
        "version_tag": pack.version_tag,
        "asset_path": pack.asset_path,
    })
}

fn runtime_workspace_bundle_to_json(bundle: &HalaOdeRuntimeWorkspaceBundle) -> Value {
    json!({
        "bundle_id": bundle.bundle_id,
        "workspace_entry": bundle.workspace_entry,
        "scheduler_entry": bundle.scheduler_entry,
        "project_entry": bundle.project_entry,
        "schema_version": bundle.schema_version,
        "version_tag": bundle.version_tag,
        "asset_path": bundle.asset_path,
        "dynamics_result_object_pack": dynamics_result_object_pack_to_json(&bundle.dynamics_result_object_pack),
        "time_advance_event_cache_pack": time_advance_event_cache_pack_to_json(&bundle.time_advance_event_cache_pack),
        "workspace_records": bundle.workspace_records(),
    })
}

fn workspace_bundle_to_json(bundle: &HalaOdeWorkspaceBundle) -> Value {
    json!({
        "bundle_id": bundle.bundle_id,
        "workspace_entry": bundle.workspace_entry,
        "scheduler_entry": bundle.scheduler_entry,
        "project_entry": bundle.project_entry,
        "schema_version": bundle.schema_version,
        "version_tag": bundle.version_tag,
        "asset_path": bundle.asset_path,
        "public_sample_ids": bundle.public_sample_ids,
        "records": bundle.records,
    })
}

fn hala_ode_archive_validation_record(
    code: &str,
    severity: &str,
    message: &str,
    context: BTreeMap<String, HalaOdeDiagnosticContextValue>,
) -> HalaOdeDiagnosticRecord {
    HalaOdeDiagnosticRecord {
        code: code.to_owned(),
        severity: severity.to_owned(),
        message: message.to_owned(),
        context,
    }
}

fn hala_ode_archive_relative_path(asset_path: &str) -> Result<PathBuf, String> {
    let normalized = asset_path.trim().replace('\\', "/");
    if normalized.is_empty() {
        return Err("record asset_path must be non-empty".to_owned());
    }
    if normalized.starts_with('/') || normalized.as_bytes().get(1) == Some(&b':') {
        return Err("record asset_path must be relative to the archive root".to_owned());
    }

    let archive_path = if normalized.ends_with(".json") {
        normalized
    } else {
        format!("{normalized}.json")
    };
    let mut relative = PathBuf::new();
    for part in archive_path.split('/') {
        if part.is_empty() || part == "." || part == ".." {
            return Err("record asset_path must not contain '.', '..', or empty path segments".to_owned());
        }
        relative.push(part);
    }
    Ok(relative)
}

fn hala_ode_write_json_value(path: &Path, value: &Value) -> Result<(), String> {
    let payload = serde_json::to_string_pretty(value)
        .map_err(|exc| format!("failed to serialize JSON payload: {exc}"))?;
    fs::write(path, payload).map_err(|exc| format!("failed to write {}: {exc}", path.display()))
}

fn hala_ode_load_archive_value(path: &Path, label: &str) -> Result<Value, String> {
    let payload = fs::read_to_string(path)
        .map_err(|exc| format!("{label} could not be read: {exc}"))?;
    serde_json::from_str(&payload).map_err(|exc| format!("{label} is not valid JSON: {exc}"))
}

fn hala_ode_load_archive_mapping(path: &Path, label: &str) -> Result<Map<String, Value>, String> {
    match hala_ode_load_archive_value(path, label)? {
        Value::Object(mapping) => Ok(mapping),
        _ => Err(format!("{label} must decode to a mapping")),
    }
}

fn ode_required_object<'a>(value: &'a Value, label: &str) -> Result<&'a Map<String, Value>, String> {
    value
        .as_object()
        .ok_or_else(|| format!("{label} must be a mapping"))
}

fn ode_required_field<'a>(
    payload: &'a Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<&'a Value, String> {
    payload
        .get(field_name)
        .ok_or_else(|| format!("{owner}.{field_name} must be present"))
}

fn ode_required_text_field<'a>(
    payload: &'a Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<&'a str, String> {
    let value = ode_required_field(payload, field_name, owner)?;
    let text = value
        .as_str()
        .ok_or_else(|| format!("{owner}.{field_name} must be a string"))?;
    if text.trim().is_empty() {
        return Err(format!("{owner}.{field_name} must not be empty"));
    }
    Ok(text)
}

fn ode_required_bool_field(
    payload: &Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<bool, String> {
    ode_required_field(payload, field_name, owner)?
        .as_bool()
        .ok_or_else(|| format!("{owner}.{field_name} must be a boolean"))
}

fn ode_required_u32_field(
    payload: &Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<u32, String> {
    let value = ode_required_field(payload, field_name, owner)?
        .as_u64()
        .ok_or_else(|| format!("{owner}.{field_name} must be an unsigned integer"))?;
    u32::try_from(value).map_err(|_| format!("{owner}.{field_name} must fit into u32"))
}

fn ode_required_usize_field(
    payload: &Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<usize, String> {
    let value = ode_required_field(payload, field_name, owner)?
        .as_u64()
        .ok_or_else(|| format!("{owner}.{field_name} must be an unsigned integer"))?;
    usize::try_from(value).map_err(|_| format!("{owner}.{field_name} must fit into usize"))
}

fn ode_required_f64_field(
    payload: &Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<f64, String> {
    let value = ode_required_field(payload, field_name, owner)?
        .as_f64()
        .ok_or_else(|| format!("{owner}.{field_name} must be a finite number"))?;
    if !value.is_finite() {
        return Err(format!("{owner}.{field_name} must be a finite number"));
    }
    Ok(value)
}

fn ode_optional_object_field<'a>(
    payload: &'a Map<String, Value>,
    field_name: &str,
    owner: &str,
) -> Result<Option<&'a Map<String, Value>>, String> {
    match payload.get(field_name) {
        None | Some(Value::Null) => Ok(None),
        Some(value) => Ok(Some(ode_required_object(value, &format!("{owner}.{field_name}"))?)),
    }
}

fn ode_string_vec_value(value: &Value, label: &str) -> Result<Vec<String>, String> {
    let items = value
        .as_array()
        .ok_or_else(|| format!("{label} must be an array of strings"))?;
    let mut result = Vec::with_capacity(items.len());
    for (index, item) in items.iter().enumerate() {
        let text = item
            .as_str()
            .ok_or_else(|| format!("{label}[{index}] must be a string"))?;
        result.push(text.to_owned());
    }
    Ok(result)
}

fn ode_f64_vec_value(value: &Value, label: &str) -> Result<Vec<f64>, String> {
    let items = value
        .as_array()
        .ok_or_else(|| format!("{label} must be an array of numbers"))?;
    let mut result = Vec::with_capacity(items.len());
    for (index, item) in items.iter().enumerate() {
        let number = item
            .as_f64()
            .ok_or_else(|| format!("{label}[{index}] must be a finite number"))?;
        if !number.is_finite() {
            return Err(format!("{label}[{index}] must be a finite number"));
        }
        result.push(number);
    }
    Ok(result)
}

fn ode_matrix_value(value: &Value, label: &str) -> Result<Vec<Vec<f64>>, String> {
    let rows = value
        .as_array()
        .ok_or_else(|| format!("{label} must be an array of number arrays"))?;
    let mut result = Vec::with_capacity(rows.len());
    for (index, row) in rows.iter().enumerate() {
        result.push(ode_f64_vec_value(row, &format!("{label}[{index}]"))?);
    }
    Ok(result)
}

fn ode_diagnostic_context_from_value(
    value: &Value,
    label: &str,
) -> Result<BTreeMap<String, HalaOdeDiagnosticContextValue>, String> {
    let payload = value
        .as_object()
        .ok_or_else(|| format!("{label} must be a mapping"))?;
    let mut context = BTreeMap::new();
    for (key, item) in payload {
        let parsed = match item {
            Value::String(text) => HalaOdeDiagnosticContextValue::Text(text.clone()),
            Value::Bool(flag) => HalaOdeDiagnosticContextValue::Bool(*flag),
            Value::Number(number) => {
                if let Some(integer) = number.as_i64() {
                    HalaOdeDiagnosticContextValue::Integer(integer)
                } else if let Some(unsigned) = number.as_u64() {
                    let integer = i64::try_from(unsigned)
                        .map_err(|_| format!("{label}.{key} integer value is too large"))?;
                    HalaOdeDiagnosticContextValue::Integer(integer)
                } else if let Some(float_value) = number.as_f64() {
                    HalaOdeDiagnosticContextValue::Float(float_value)
                } else {
                    return Err(format!("{label}.{key} must be a supported JSON scalar"));
                }
            }
            Value::Array(_) => {
                HalaOdeDiagnosticContextValue::TextList(ode_string_vec_value(
                    item,
                    &format!("{label}.{key}"),
                )?)
            }
            _ => {
                return Err(format!(
                    "{label}.{key} must be a string, number, boolean, or string array"
                ))
            }
        };
        context.insert(key.clone(), parsed);
    }
    Ok(context)
}

fn hala_ode_diagnostic_record_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeDiagnosticRecord, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeDiagnosticRecord {
        code: ode_required_text_field(payload, "code", label)?.to_owned(),
        severity: ode_required_text_field(payload, "severity", label)?.to_owned(),
        message: ode_required_text_field(payload, "message", label)?.to_owned(),
        context: match payload.get("context") {
            None => BTreeMap::new(),
            Some(context) => ode_diagnostic_context_from_value(context, &format!("{label}.context"))?,
        },
    })
}

fn hala_ode_parameter_binding_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeParameterBinding, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeParameterBinding {
        parameter_name: ode_required_text_field(payload, "parameter_name", label)?.to_owned(),
        parameter_value: ode_required_f64_field(payload, "parameter_value", label)?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
        role: ode_required_text_field(payload, "role", label)?.to_owned(),
    })
}

fn hala_ode_event_rule_contract_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeEventRuleContract, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeEventRuleContract {
        rule_name: ode_required_text_field(payload, "rule_name", label)?.to_owned(),
        direction: ode_required_text_field(payload, "direction", label)?.to_owned(),
        terminal: ode_required_bool_field(payload, "terminal", label)?,
        enabled: ode_required_bool_field(payload, "enabled", label)?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
    })
}

fn hala_ode_error_control_profile_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeErrorControlProfile, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeErrorControlProfile {
        solver_name: ode_required_text_field(payload, "solver_name", label)?.to_owned(),
        method_family: ode_required_text_field(payload, "method_family", label)?.to_owned(),
        step_controller: ode_required_text_field(payload, "step_controller", label)?.to_owned(),
        tolerance_mode: ode_required_text_field(payload, "tolerance_mode", label)?.to_owned(),
        error_norm_kind: ode_required_text_field(payload, "error_norm_kind", label)?.to_owned(),
        rtol: ode_required_f64_field(payload, "rtol", label)?,
        atol: ode_required_f64_field(payload, "atol", label)?,
        max_steps: ode_required_usize_field(payload, "max_steps", label)?,
        initial_step: ode_required_f64_field(payload, "initial_step", label)?,
        min_step: ode_required_f64_field(payload, "min_step", label)?,
        max_step: ode_required_f64_field(payload, "max_step", label)?,
        adaptive: ode_required_bool_field(payload, "adaptive", label)?,
        dense_output: ode_required_bool_field(payload, "dense_output", label)?,
    })
}

fn hala_ode_system_definition_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeSystemDefinition, String> {
    let payload = ode_required_object(value, label)?;
    let parameter_names =
        ode_string_vec_value(ode_required_field(payload, "parameter_names", label)?, &format!("{label}.parameter_names"))?;
    let event_rule_names =
        ode_string_vec_value(ode_required_field(payload, "event_rule_names", label)?, &format!("{label}.event_rule_names"))?;
    let integration_targets = ode_string_vec_value(
        ode_required_field(payload, "integration_targets", label)?,
        &format!("{label}.integration_targets"),
    )?;
    let parameter_bindings = ode_required_field(payload, "parameter_bindings", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.parameter_bindings must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_parameter_binding_from_value(item, &format!("{label}.parameter_bindings[{index}]"))
        })
        .collect::<Result<Vec<_>, _>>()?;
    let event_rule_contracts = ode_required_field(payload, "event_rule_contracts", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.event_rule_contracts must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_event_rule_contract_from_value(item, &format!("{label}.event_rule_contracts[{index}]"))
        })
        .collect::<Result<Vec<_>, _>>()?;

    Ok(HalaOdeSystemDefinition {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        system_type: ode_required_text_field(payload, "system_type", label)?.to_owned(),
        n_vars: ode_required_usize_field(payload, "n_vars", label)?,
        parameter_names,
        event_rule_names,
        integration_targets,
        parameter_bindings,
        event_rule_contracts,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "dynamics_result_object_pack/system_definition_object",
    })
}

fn hala_ode_initial_value_specification_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeInitialValueSpecification, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeInitialValueSpecification {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        t0: ode_required_f64_field(payload, "t0", label)?,
        state_labels: ode_string_vec_value(
            ode_required_field(payload, "state_labels", label)?,
            &format!("{label}.state_labels"),
        )?,
        y0: ode_f64_vec_value(
            ode_required_field(payload, "y0", label)?,
            &format!("{label}.y0"),
        )?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
        consistent: ode_required_bool_field(payload, "consistent", label)?,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/initial_value_specification",
    })
}

fn hala_ode_step_trace_record_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeStepTraceRecord, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeStepTraceRecord {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        solver_name: ode_required_text_field(payload, "solver_name", label)?.to_owned(),
        accepted_steps: ode_required_usize_field(payload, "accepted_steps", label)?,
        rejected_steps: ode_required_usize_field(payload, "rejected_steps", label)?,
        event_hits: ode_required_usize_field(payload, "event_hits", label)?,
        time_grid: ode_f64_vec_value(
            ode_required_field(payload, "time_grid", label)?,
            &format!("{label}.time_grid"),
        )?,
        state_preview: ode_matrix_value(
            ode_required_field(payload, "state_preview", label)?,
            &format!("{label}.state_preview"),
        )?,
        error_control_profile: match ode_optional_object_field(payload, "error_control_profile", label)? {
            None => None,
            Some(profile) => Some(hala_ode_error_control_profile_from_value(
                &Value::Object(profile.clone()),
                &format!("{label}.error_control_profile"),
            )?),
        },
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/step_trace_record",
    })
}

fn hala_ode_event_object_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeEventObject, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeEventObject {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        rule_name: ode_required_text_field(payload, "rule_name", label)?.to_owned(),
        event_index: ode_required_usize_field(payload, "event_index", label)?,
        t_event: ode_required_f64_field(payload, "t_event", label)?,
        state_snapshot: ode_f64_vec_value(
            ode_required_field(payload, "state_snapshot", label)?,
            &format!("{label}.state_snapshot"),
        )?,
        bracket_start_time: None,
        bracket_end_time: None,
        location_method: None,
        direction: ode_required_text_field(payload, "direction", label)?.to_owned(),
        terminal: ode_required_bool_field(payload, "terminal", label)?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/event_object",
    })
}

fn hala_ode_root_location_record_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeRootLocationRecord, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeRootLocationRecord {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        rule_name: ode_required_text_field(payload, "rule_name", label)?.to_owned(),
        event_index: ode_required_usize_field(payload, "event_index", label)?,
        bracket_start_time: ode_required_f64_field(payload, "bracket_start_time", label)?,
        bracket_end_time: ode_required_f64_field(payload, "bracket_end_time", label)?,
        located_time: ode_required_f64_field(payload, "located_time", label)?,
        location_method: ode_required_text_field(payload, "location_method", label)?.to_owned(),
        direction: ode_required_text_field(payload, "direction", label)?.to_owned(),
        terminal: ode_required_bool_field(payload, "terminal", label)?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/root_location_record",
    })
}

fn hala_ode_jump_state_pack_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeJumpStatePack, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeJumpStatePack {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        rule_name: ode_required_text_field(payload, "rule_name", label)?.to_owned(),
        event_index: ode_required_usize_field(payload, "event_index", label)?,
        t_event: ode_required_f64_field(payload, "t_event", label)?,
        pre_event_time: ode_required_f64_field(payload, "pre_event_time", label)?,
        post_event_time: ode_required_f64_field(payload, "post_event_time", label)?,
        pre_event_state: ode_f64_vec_value(
            ode_required_field(payload, "pre_event_state", label)?,
            &format!("{label}.pre_event_state"),
        )?,
        event_state: ode_f64_vec_value(
            ode_required_field(payload, "event_state", label)?,
            &format!("{label}.event_state"),
        )?,
        post_event_state: ode_f64_vec_value(
            ode_required_field(payload, "post_event_state", label)?,
            &format!("{label}.post_event_state"),
        )?,
        jump_applied: ode_required_bool_field(payload, "jump_applied", label)?,
        terminal: ode_required_bool_field(payload, "terminal", label)?,
        source_tag: ode_required_text_field(payload, "source_tag", label)?.to_owned(),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/jump_state_pack",
    })
}

fn hala_ode_event_audit_report_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeEventAuditReport, String> {
    let payload = ode_required_object(value, label)?;
    let event_objects = ode_required_field(payload, "event_objects", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.event_objects must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_event_object_from_value(item, &format!("{label}.event_objects[{index}]"))
        })
        .collect::<Result<Vec<_>, _>>()?;
    let root_location_records = ode_required_field(payload, "root_location_records", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.root_location_records must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_root_location_record_from_value(
                item,
                &format!("{label}.root_location_records[{index}]"),
            )
        })
        .collect::<Result<Vec<_>, _>>()?;
    let jump_state_packs = ode_required_field(payload, "jump_state_packs", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.jump_state_packs must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_jump_state_pack_from_value(item, &format!("{label}.jump_state_packs[{index}]"))
        })
        .collect::<Result<Vec<_>, _>>()?;
    let diagnostics = ode_required_field(payload, "diagnostics", label)?
        .as_array()
        .ok_or_else(|| format!("{label}.diagnostics must be an array"))?
        .iter()
        .enumerate()
        .map(|(index, item)| {
            hala_ode_diagnostic_record_from_value(item, &format!("{label}.diagnostics[{index}]"))
        })
        .collect::<Result<Vec<_>, _>>()?;

    let event_count = ode_required_usize_field(payload, "event_count", label)?;
    let terminal_event_count = ode_required_usize_field(payload, "terminal_event_count", label)?;
    if event_count != event_objects.len() {
        return Err(format!("{label}.event_count must match event_objects length"));
    }
    if terminal_event_count != event_objects.iter().filter(|item| item.terminal).count() {
        return Err(format!(
            "{label}.terminal_event_count must match the number of terminal event_objects"
        ));
    }
    if root_location_records.len() != event_count {
        return Err(format!(
            "{label}.root_location_records must align one-to-one with event_objects"
        ));
    }
    if jump_state_packs.len() != event_count {
        return Err(format!(
            "{label}.jump_state_packs must align one-to-one with event_objects"
        ));
    }

    Ok(HalaOdeEventAuditReport {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: ode_required_text_field(payload, "system_id", label)?.to_owned(),
        solver_name: ode_required_text_field(payload, "solver_name", label)?.to_owned(),
        event_count,
        terminal_event_count,
        event_objects,
        root_location_records,
        jump_state_packs,
        diagnostics,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/event_audit_report",
    })
}

fn hala_ode_result_archive_from_value(
    value: &Value,
    label: &str,
) -> Result<HalaOdeResultArchive, String> {
    let payload = ode_required_object(value, label)?;
    Ok(HalaOdeResultArchive {
        schema_version: ode_required_u32_field(payload, "schema_version", label)?,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_definition: hala_ode_system_definition_from_value(
            ode_required_field(payload, "system_definition", label)?,
            &format!("{label}.system_definition"),
        )?,
        initial_values: hala_ode_initial_value_specification_from_value(
            ode_required_field(payload, "initial_values", label)?,
            &format!("{label}.initial_values"),
        )?,
        step_trace: hala_ode_step_trace_record_from_value(
            ode_required_field(payload, "step_trace", label)?,
            &format!("{label}.step_trace"),
        )?,
        status: ode_required_text_field(payload, "status", label)?.to_owned(),
        message: ode_required_text_field(payload, "message", label)?.to_owned(),
        workspace_targets: ode_string_vec_value(
            ode_required_field(payload, "workspace_targets", label)?,
            &format!("{label}.workspace_targets"),
        )?,
        diagnostics: ode_required_field(payload, "diagnostics", label)?
            .as_array()
            .ok_or_else(|| format!("{label}.diagnostics must be an array"))?
            .iter()
            .enumerate()
            .map(|(index, item)| {
                hala_ode_diagnostic_record_from_value(item, &format!("{label}.diagnostics[{index}]"))
            })
            .collect::<Result<Vec<_>, _>>()?,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "dynamics_result_object_pack/result_archive",
    })
}

fn hala_ode_runtime_workspace_bundle_from_value(
    value: &Value,
) -> Result<HalaOdeRuntimeWorkspaceBundle, String> {
    let payload = ode_required_object(value, "runtime_workspace_bundle")?;
    let dynamics_payload = ode_required_object(
        ode_required_field(payload, "dynamics_result_object_pack", "runtime_workspace_bundle")?,
        "runtime_workspace_bundle.dynamics_result_object_pack",
    )?;
    let time_payload = ode_required_object(
        ode_required_field(payload, "time_advance_event_cache_pack", "runtime_workspace_bundle")?,
        "runtime_workspace_bundle.time_advance_event_cache_pack",
    )?;

    let system_definition = hala_ode_system_definition_from_value(
        ode_required_field(
            dynamics_payload,
            "system_definition",
            "runtime_workspace_bundle.dynamics_result_object_pack",
        )?,
        "runtime_workspace_bundle.dynamics_result_object_pack.system_definition",
    )?;
    let result_archive = hala_ode_result_archive_from_value(
        ode_required_field(
            dynamics_payload,
            "result_archive",
            "runtime_workspace_bundle.dynamics_result_object_pack",
        )?,
        "runtime_workspace_bundle.dynamics_result_object_pack.result_archive",
    )?;
    let initial_values = hala_ode_initial_value_specification_from_value(
        ode_required_field(
            time_payload,
            "initial_values",
            "runtime_workspace_bundle.time_advance_event_cache_pack",
        )?,
        "runtime_workspace_bundle.time_advance_event_cache_pack.initial_values",
    )?;
    let step_trace = hala_ode_step_trace_record_from_value(
        ode_required_field(
            time_payload,
            "step_trace",
            "runtime_workspace_bundle.time_advance_event_cache_pack",
        )?,
        "runtime_workspace_bundle.time_advance_event_cache_pack.step_trace",
    )?;
    let event_audit_report = hala_ode_event_audit_report_from_value(
        ode_required_field(
            time_payload,
            "event_audit_report",
            "runtime_workspace_bundle.time_advance_event_cache_pack",
        )?,
        "runtime_workspace_bundle.time_advance_event_cache_pack.event_audit_report",
    )?;

    if event_audit_report.system_id != system_definition.system_id {
        return Err(
            "runtime_workspace_bundle.event_audit_report.system_id must match system_definition.system_id"
                .to_owned(),
        );
    }
    if event_audit_report.solver_name != step_trace.solver_name {
        return Err(
            "runtime_workspace_bundle.event_audit_report.solver_name must match step_trace.solver_name"
                .to_owned(),
        );
    }

    let dynamics_pack = hala_ode_dynamics_result_object_pack(&system_definition, &result_archive);
    let integration_targets = ode_string_vec_value(
        ode_required_field(
            time_payload,
            "integration_targets",
            "runtime_workspace_bundle.time_advance_event_cache_pack",
        )?,
        "runtime_workspace_bundle.time_advance_event_cache_pack.integration_targets",
    )?;
    let time_pack = hala_ode_time_advance_event_cache_pack(
        &initial_values,
        &step_trace,
        &event_audit_report,
        &integration_targets,
    );
    let bundle = hala_ode_runtime_workspace_bundle(&dynamics_pack, &time_pack);

    if runtime_workspace_bundle_to_json(&bundle) != value.clone() {
        return Err(
            "archived ODE runtime workspace bundle payload does not round-trip through the frozen object constructors"
                .to_owned(),
        );
    }
    Ok(bundle)
}

pub fn hala_ode_workspace_bundle_from_value(
    value: &Value,
) -> Result<HalaOdeWorkspaceBundle, String> {
    let payload = ode_required_object(value, "workspace_bundle")?;
    let bundle_id = ode_required_text_field(payload, "bundle_id", "workspace_bundle")?;
    let workspace_entry =
        ode_required_text_field(payload, "workspace_entry", "workspace_bundle")?;
    let scheduler_entry =
        ode_required_text_field(payload, "scheduler_entry", "workspace_bundle")?;
    let project_entry =
        ode_required_text_field(payload, "project_entry", "workspace_bundle")?;
    let schema_version =
        ode_required_u32_field(payload, "schema_version", "workspace_bundle")?;
    let version_tag = ode_required_text_field(payload, "version_tag", "workspace_bundle")?;
    let asset_path = ode_required_text_field(payload, "asset_path", "workspace_bundle")?;
    let public_sample_ids = ode_string_vec_value(
        ode_required_field(payload, "public_sample_ids", "workspace_bundle")?,
        "workspace_bundle.public_sample_ids",
    )?;
    let records = ode_required_field(payload, "records", "workspace_bundle")?
        .as_array()
        .ok_or_else(|| "workspace_bundle.records must be an array".to_owned())?
        .clone();

    if bundle_id != HALA_ODE_WORKSPACE_BUNDLE_ID {
        return Err("bundle_id must equal the frozen ODE workspace bundle id".to_owned());
    }
    if workspace_entry != HALA_ODE_WORKSPACE_ENTRY {
        return Err(format!(
            "workspace_bundle.workspace_entry must equal the frozen workspace entry {}",
            HALA_ODE_WORKSPACE_ENTRY
        ));
    }
    if scheduler_entry != HALA_ODE_SCHEDULER_ENTRY {
        return Err(format!(
            "workspace_bundle.scheduler_entry must equal the frozen scheduler entry {}",
            HALA_ODE_SCHEDULER_ENTRY
        ));
    }
    if project_entry != HALA_ODE_PROJECT_ENTRY {
        return Err(format!(
            "workspace_bundle.project_entry must equal the frozen project entry {}",
            HALA_ODE_PROJECT_ENTRY
        ));
    }
    if schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION {
        return Err("schema_version must equal the frozen ODE object schema version".to_owned());
    }
    if version_tag != HALA_ODE_OBJECT_VERSION_TAG {
        return Err("version_tag must equal the frozen ODE version tag".to_owned());
    }
    if asset_path != HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH {
        return Err(format!(
            "workspace_bundle.asset_path must equal the frozen asset path {}",
            HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH
        ));
    }
    let expected_public_sample_ids = ode_expected_public_sample_ids();
    let normalized_public_sample_ids = public_sample_ids
        .iter()
        .map(|sample_id| sample_id.as_str())
        .collect::<Vec<_>>();
    if normalized_public_sample_ids != expected_public_sample_ids {
        return Err(
            "workspace_bundle.public_sample_ids must match acceptance_report.public_sample_ids"
                .to_owned(),
        );
    }

    let bundle = HalaOdeWorkspaceBundle {
        bundle_id: HALA_ODE_WORKSPACE_BUNDLE_ID,
        records,
        public_sample_ids: expected_public_sample_ids,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY,
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY,
        project_entry: HALA_ODE_PROJECT_ENTRY,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH,
    };

    hala_ode_validate_builtin_workspace_bundle(&bundle)?;
    if workspace_bundle_to_json(&bundle) != value.clone() {
        return Err(
            "built-in ODE workspace bundle payload does not round-trip through the frozen bundle loader"
                .to_owned(),
        );
    }
    Ok(bundle)
}

pub fn hala_ode_load_builtin_workspace_bundle() -> Result<HalaOdeWorkspaceBundle, String> {
    let value: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
        .map_err(|err| format!("built-in workspace bundle JSON is invalid: {err}"))?;
    hala_ode_workspace_bundle_from_value(&value)
}

pub fn hala_ode_archive_assets(root: impl AsRef<Path>) -> Result<BTreeMap<String, PathBuf>, String> {
    let root = root.as_ref();
    fs::create_dir_all(root)
        .map_err(|exc| format!("failed to create archive root {}: {exc}", root.display()))?;

    let mut written = BTreeMap::new();
    for asset_name in hala_ode_asset_names() {
        let relative_path = hala_ode_asset_relative_path(asset_name)
            .ok_or_else(|| format!("unknown ODE asset path for {asset_name}"))?;
        let target = root.join(relative_path);
        if let Some(parent) = target.parent() {
            fs::create_dir_all(parent)
                .map_err(|exc| format!("failed to create archive directory {}: {exc}", parent.display()))?;
        }
        let payload = hala_ode_asset(asset_name)
            .ok_or_else(|| format!("unknown ODE asset payload for {asset_name}"))?;
        fs::write(&target, payload)
            .map_err(|exc| format!("failed to write {}: {exc}", target.display()))?;
        written.insert((*asset_name).to_owned(), target);
    }
    Ok(written)
}

pub fn hala_ode_archive_workspace_records(
    root: impl AsRef<Path>,
    records: &[Value],
) -> Result<BTreeMap<String, PathBuf>, String> {
    let root = root.as_ref();
    fs::create_dir_all(root)
        .map_err(|exc| format!("failed to create archive root {}: {exc}", root.display()))?;

    let mut written = BTreeMap::new();
    for (index, record) in records.iter().enumerate() {
        let payload = ode_required_object(record, &format!("workspace_records[{index}]"))?;
        let asset_path = ode_required_text_field(payload, "asset_path", &format!("workspace_records[{index}]"))?;
        let relative_path = hala_ode_archive_relative_path(asset_path)?;
        let archive_name = relative_path.to_string_lossy().replace('\\', "/");
        if written.contains_key(&archive_name) {
            return Err(format!("duplicate workspace record asset_path: {asset_path}"));
        }
        let target = root.join(&relative_path);
        if let Some(parent) = target.parent() {
            fs::create_dir_all(parent)
                .map_err(|exc| format!("failed to create archive directory {}: {exc}", parent.display()))?;
        }
        hala_ode_write_json_value(&target, record)?;
        written.insert(archive_name, target);
    }
    Ok(written)
}

pub fn hala_ode_archive_runtime_workspace_bundle(
    root: impl AsRef<Path>,
    bundle: &HalaOdeRuntimeWorkspaceBundle,
) -> Result<PathBuf, String> {
    let root = root.as_ref();
    fs::create_dir_all(root)
        .map_err(|exc| format!("failed to create archive root {}: {exc}", root.display()))?;
    let relative_path = hala_ode_archive_relative_path(bundle.asset_path)?;
    let target = root.join(relative_path);
    if let Some(parent) = target.parent() {
        fs::create_dir_all(parent)
            .map_err(|exc| format!("failed to create archive directory {}: {exc}", parent.display()))?;
    }
    hala_ode_write_json_value(&target, &runtime_workspace_bundle_to_json(bundle))?;
    Ok(target)
}

pub fn hala_ode_archive_workspace_package(
    root: impl AsRef<Path>,
    bundle: &HalaOdeRuntimeWorkspaceBundle,
) -> Result<HalaOdeArchivedWorkspacePackage, String> {
    let root = root.as_ref();
    let foundation_assets = hala_ode_archive_assets(root)?;
    let runtime_workspace_bundle = hala_ode_archive_runtime_workspace_bundle(root, bundle)?;
    let workspace_records = hala_ode_archive_workspace_records(root, &bundle.workspace_records())?;
    Ok(HalaOdeArchivedWorkspacePackage {
        foundation_assets,
        workspace_records,
        runtime_workspace_bundle,
    })
}

pub fn hala_ode_validate_archived_workspace_package(
    root: impl AsRef<Path>,
) -> HalaOdeArchiveValidationReport {
    let root = root.as_ref();
    let mut diagnostics = Vec::new();
    let mut valid = true;

    if !root.exists() {
        diagnostics.push(hala_ode_archive_validation_record(
            "HALA_ODE_ARCHIVE_ROOT_MISSING",
            "warning",
            "archived ODE workspace package root does not exist",
            diagnostic_text_context("root", &root.display().to_string()),
        ));
        return HalaOdeArchiveValidationReport {
            validation_id: "archived_workspace_package.ode_ivp".to_owned(),
            valid: false,
            diagnostics,
        };
    }

    if !root.is_dir() {
        diagnostics.push(hala_ode_archive_validation_record(
            "HALA_ODE_ARCHIVE_ROOT_INVALID",
            "warning",
            "archived ODE workspace package root must be a directory",
            diagnostic_text_context("root", &root.display().to_string()),
        ));
        return HalaOdeArchiveValidationReport {
            validation_id: "archived_workspace_package.ode_ivp".to_owned(),
            valid: false,
            diagnostics,
        };
    }

    for asset_name in hala_ode_asset_names() {
        let Some(relative_path) = hala_ode_asset_relative_path(asset_name) else {
            diagnostics.push(hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_LOAD_FAILED",
                "warning",
                "archived ODE foundation asset is not registered in the frozen asset map",
                diagnostic_text_context("asset_name", asset_name),
            ));
            valid = false;
            continue;
        };
        let asset_path = root.join(relative_path);
        if !asset_path.exists() {
            diagnostics.push(hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_MISSING",
                "warning",
                "archived ODE workspace package is missing a frozen foundation asset",
                diagnostic_context(&[
                    (
                        "asset_name",
                        HalaOdeDiagnosticContextValue::Text((*asset_name).to_owned()),
                    ),
                    (
                        "expected_path",
                        HalaOdeDiagnosticContextValue::Text(asset_path.display().to_string()),
                    ),
                ]),
            ));
            valid = false;
            continue;
        }

        let archived_asset = match hala_ode_load_archive_mapping(
            &asset_path,
            &format!("frozen foundation asset {asset_name}"),
        ) {
            Ok(asset) => asset,
            Err(error) => {
                diagnostics.push(hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_LOAD_FAILED",
                    "warning",
                    "archived ODE foundation asset could not be loaded as a mapping",
                    diagnostic_context(&[
                        (
                            "asset_name",
                            HalaOdeDiagnosticContextValue::Text((*asset_name).to_owned()),
                        ),
                        (
                            "asset_path",
                            HalaOdeDiagnosticContextValue::Text(asset_path.display().to_string()),
                        ),
                        ("error", HalaOdeDiagnosticContextValue::Text(error)),
                    ]),
                ));
                valid = false;
                continue;
            }
        };

        let shipped_value = match hala_ode_asset(asset_name)
            .ok_or_else(|| format!("missing frozen ODE asset {asset_name}"))
            .and_then(|payload| {
                serde_json::from_str::<Value>(payload)
                    .map_err(|exc| format!("failed to parse shipped asset {asset_name}: {exc}"))
            }) {
            Ok(Value::Object(value)) => Value::Object(archived_asset.clone()).eq(&Value::Object(value)),
            Ok(_) => false,
            Err(_) => false,
        };
        if !shipped_value {
            diagnostics.push(hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_FOUNDATION_ASSET_CONTENT_MISMATCH",
                "warning",
                "archived ODE foundation asset content does not match the frozen resource",
                diagnostic_context(&[
                    (
                        "asset_name",
                        HalaOdeDiagnosticContextValue::Text((*asset_name).to_owned()),
                    ),
                    (
                        "asset_path",
                        HalaOdeDiagnosticContextValue::Text(asset_path.display().to_string()),
                    ),
                ]),
            ));
            valid = false;
        }
    }

    let runtime_bundle_path = match hala_ode_archive_relative_path(HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH) {
        Ok(relative) => root.join(relative),
        Err(error) => {
            diagnostics.push(hala_ode_archive_validation_record(
                "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
                "warning",
                "archived ODE runtime workspace bundle uses an invalid relative asset path",
                diagnostic_text_context("error", &error),
            ));
            return HalaOdeArchiveValidationReport {
                validation_id: "archived_workspace_package.ode_ivp".to_owned(),
                valid: false,
                diagnostics,
            };
        }
    };

    let runtime_bundle = if !runtime_bundle_path.exists() {
        diagnostics.push(hala_ode_archive_validation_record(
            "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_MISSING",
            "warning",
            "archived ODE workspace package is missing the runtime workspace bundle",
            diagnostic_text_context("expected_path", &runtime_bundle_path.display().to_string()),
        ));
        valid = false;
        None
    } else {
        match hala_ode_load_archived_runtime_workspace_bundle(root) {
            Ok(bundle) => Some(bundle),
            Err(error) => {
                diagnostics.push(hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_BUNDLE_INVALID",
                    "warning",
                    "archived ODE runtime workspace bundle does not satisfy the canonical runtime contract",
                    diagnostic_context(&[
                        (
                            "asset_path",
                            HalaOdeDiagnosticContextValue::Text(runtime_bundle_path.display().to_string()),
                        ),
                        ("error", HalaOdeDiagnosticContextValue::Text(error)),
                    ]),
                ));
                valid = false;
                None
            }
        }
    };

    if let Some(bundle) = runtime_bundle {
        let runtime_records = bundle.workspace_records();
        let mut seen_asset_paths = BTreeMap::<String, usize>::new();
        for (index, record) in runtime_records.iter().enumerate() {
            let payload = match ode_required_object(record, &format!("runtime_workspace_bundle.workspace_records[{index}]")) {
                Ok(payload) => payload,
                Err(error) => {
                    diagnostics.push(hala_ode_archive_validation_record(
                        "HALA_ODE_ARCHIVE_RUNTIME_RECORD_INVALID_PATH",
                        "warning",
                        "archived ODE runtime workspace record payload is missing a valid asset_path",
                        diagnostic_context(&[
                            (
                                "record_index",
                                HalaOdeDiagnosticContextValue::Integer(index as i64),
                            ),
                            ("error", HalaOdeDiagnosticContextValue::Text(error)),
                        ]),
                    ));
                    valid = false;
                    continue;
                }
            };
            let asset_path = match ode_required_text_field(
                payload,
                "asset_path",
                &format!("runtime_workspace_bundle.workspace_records[{index}]"),
            ) {
                Ok(asset_path) => asset_path.to_owned(),
                Err(error) => {
                    diagnostics.push(hala_ode_archive_validation_record(
                        "HALA_ODE_ARCHIVE_RUNTIME_RECORD_INVALID_PATH",
                        "warning",
                        "archived ODE runtime workspace record payload is missing a valid asset_path",
                        diagnostic_context(&[
                            (
                                "record_index",
                                HalaOdeDiagnosticContextValue::Integer(index as i64),
                            ),
                            ("error", HalaOdeDiagnosticContextValue::Text(error)),
                        ]),
                    ));
                    valid = false;
                    continue;
                }
            };

            if let Some(previous_index) = seen_asset_paths.insert(asset_path.clone(), index) {
                diagnostics.push(hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_DUPLICATE",
                    "warning",
                    "archived ODE runtime workspace bundle contains duplicate record asset_path values",
                    diagnostic_context(&[
                        (
                            "asset_path",
                            HalaOdeDiagnosticContextValue::Text(asset_path.clone()),
                        ),
                        (
                            "record_index",
                            HalaOdeDiagnosticContextValue::Integer(index as i64),
                        ),
                        (
                            "previous_record_index",
                            HalaOdeDiagnosticContextValue::Integer(previous_index as i64),
                        ),
                    ]),
                ));
                valid = false;
                continue;
            }

            let record_path = match hala_ode_archive_relative_path(&asset_path) {
                Ok(relative) => root.join(relative),
                Err(error) => {
                    diagnostics.push(hala_ode_archive_validation_record(
                        "HALA_ODE_ARCHIVE_RUNTIME_RECORD_INVALID_PATH",
                        "warning",
                        "archived ODE runtime workspace record uses an invalid relative asset_path",
                        diagnostic_context(&[
                            (
                                "asset_path",
                                HalaOdeDiagnosticContextValue::Text(asset_path.clone()),
                            ),
                            (
                                "record_index",
                                HalaOdeDiagnosticContextValue::Integer(index as i64),
                            ),
                            ("error", HalaOdeDiagnosticContextValue::Text(error)),
                        ]),
                    ));
                    valid = false;
                    continue;
                }
            };

            if !record_path.exists() {
                diagnostics.push(hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_MISSING",
                    "warning",
                    "archived ODE runtime workspace package is missing a runtime record",
                    diagnostic_context(&[
                        (
                            "asset_path",
                            HalaOdeDiagnosticContextValue::Text(asset_path.clone()),
                        ),
                        (
                            "expected_path",
                            HalaOdeDiagnosticContextValue::Text(record_path.display().to_string()),
                        ),
                    ]),
                ));
                valid = false;
                continue;
            }

            let archived_record = match hala_ode_load_archive_mapping(
                &record_path,
                &format!("runtime workspace record {asset_path}"),
            ) {
                Ok(record) => record,
                Err(error) => {
                    diagnostics.push(hala_ode_archive_validation_record(
                        "HALA_ODE_ARCHIVE_RUNTIME_RECORD_LOAD_FAILED",
                        "warning",
                        "archived ODE runtime workspace record could not be loaded as a mapping",
                        diagnostic_context(&[
                            (
                                "asset_path",
                                HalaOdeDiagnosticContextValue::Text(asset_path.clone()),
                            ),
                            (
                                "record_path",
                                HalaOdeDiagnosticContextValue::Text(record_path.display().to_string()),
                            ),
                            ("error", HalaOdeDiagnosticContextValue::Text(error)),
                        ]),
                    ));
                    valid = false;
                    continue;
                }
            };

            if Value::Object(archived_record) != record.clone() {
                diagnostics.push(hala_ode_archive_validation_record(
                    "HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH",
                    "warning",
                    "archived ODE runtime workspace record content does not match the runtime bundle payload",
                    diagnostic_context(&[
                        (
                            "asset_path",
                            HalaOdeDiagnosticContextValue::Text(asset_path),
                        ),
                        (
                            "record_path",
                            HalaOdeDiagnosticContextValue::Text(record_path.display().to_string()),
                        ),
                    ]),
                ));
                valid = false;
            }
        }
    }

    if valid {
        diagnostics.push(hala_ode_archive_validation_record(
            "HALA_ODE_ARCHIVE_VALIDATED",
            "info",
            "archived ODE workspace package matches the canonical frozen assets and runtime bundle records",
            diagnostic_text_context("root", &root.display().to_string()),
        ));
    }

    HalaOdeArchiveValidationReport {
        validation_id: "archived_workspace_package.ode_ivp".to_owned(),
        valid,
        diagnostics,
    }
}

fn hala_ode_require_valid_archived_workspace_package(
    root: impl AsRef<Path>,
) -> Result<HalaOdeArchiveValidationReport, String> {
    let report = hala_ode_validate_archived_workspace_package(root);
    if report.valid {
        return Ok(report);
    }

    let mut codes = Vec::<String>::new();
    for diagnostic in &report.diagnostics {
        if !codes.iter().any(|code| code == &diagnostic.code) {
            codes.push(diagnostic.code.clone());
        }
    }
    let summary = if codes.is_empty() {
        "HALA_ODE_ARCHIVE_VALIDATION_FAILED".to_owned()
    } else {
        codes.join(", ")
    };
    Err(format!(
        "archived ODE workspace package failed validation: {summary}; call hala_ode_validate_archived_workspace_package() for detailed diagnostics"
    ))
}

pub fn hala_ode_load_archived_runtime_workspace_bundle(
    root: impl AsRef<Path>,
) -> Result<HalaOdeRuntimeWorkspaceBundle, String> {
    let root = root.as_ref();
    if !root.exists() {
        return Err("archived ODE runtime root does not exist".to_owned());
    }
    if !root.is_dir() {
        return Err("archived ODE runtime root must be a directory".to_owned());
    }

    let bundle_path = root.join(hala_ode_archive_relative_path(
        HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
    )?);
    if !bundle_path.exists() {
        return Err("archived ODE runtime workspace bundle is missing".to_owned());
    }

    let bundle_payload = hala_ode_load_archive_value(&bundle_path, "runtime workspace bundle")?;
    hala_ode_runtime_workspace_bundle_from_value(&bundle_payload)
}

pub fn hala_ode_load_archived_formal_result(
    root: impl AsRef<Path>,
) -> Result<HalaOdeArchivedFormalResult, String> {
    let archive_root = root.as_ref().to_path_buf();
    let validation_report = hala_ode_require_valid_archived_workspace_package(&archive_root)?;
    let workspace_bundle = hala_ode_load_archived_runtime_workspace_bundle(&archive_root)?;
    Ok(HalaOdeArchivedFormalResult {
        archive_root,
        workspace_bundle,
        validation_report: Some(validation_report),
    })
}

fn hala_ode_event_direction(direction: &str) -> String {
    match direction.trim().to_ascii_lowercase().as_str() {
        "any" | "either" | "both" => "any".to_owned(),
        "rising" | "positive" | "positive_crossing" | "increasing" => "rising".to_owned(),
        "falling" | "negative" | "negative_crossing" | "decreasing" => "falling".to_owned(),
        normalized if !normalized.is_empty() => normalized.to_owned(),
        _ => "any".to_owned(),
    }
}

fn hala_ode_event_source_tag(rule_name: &str, source_tag: &str) -> String {
    let normalized = source_tag.trim();
    if normalized.is_empty() {
        format!("event_rule::{rule_name}")
    } else {
        normalized.to_owned()
    }
}

fn hala_ode_event_bracket_indices(time_grid: &[f64], t_event: f64) -> (usize, usize) {
    if time_grid.len() <= 1 {
        return (0, 0);
    }

    let tolerance = 1.0e-12 * f64::max(1.0, t_event.abs());
    let insertion = time_grid.partition_point(|time| *time < t_event);

    if insertion < time_grid.len() && (time_grid[insertion] - t_event).abs() <= tolerance {
        return if insertion == 0 {
            (0, 1)
        } else {
            (insertion - 1, insertion)
        };
    }

    if insertion == 0 {
        return (0, 1);
    }
    if insertion >= time_grid.len() {
        return (time_grid.len() - 2, time_grid.len() - 1);
    }

    (insertion - 1, insertion)
}

fn hala_ode_step_trace_state_at_time(
    time_grid: &[f64],
    state_preview: &[Vec<f64>],
    target_time: f64,
) -> Vec<f64> {
    if time_grid.is_empty() || state_preview.is_empty() {
        return Vec::new();
    }

    let tolerance = 1.0e-12 * f64::max(1.0, target_time.abs());
    for (index, time_value) in time_grid.iter().enumerate() {
        if (*time_value - target_time).abs() <= tolerance {
            return state_preview[index].clone();
        }
    }

    let (left_index, right_index) = hala_ode_event_bracket_indices(time_grid, target_time);
    let left_time = time_grid[left_index];
    let right_time = time_grid[right_index];
    let left_state = &state_preview[left_index];
    let right_state = &state_preview[right_index];

    if (right_time - left_time).abs() <= tolerance {
        return right_state.clone();
    }

    let blend = (target_time - left_time) / (right_time - left_time);
    left_state
        .iter()
        .zip(right_state.iter())
        .map(|(left_component, right_component)| {
            left_component + blend * (right_component - left_component)
        })
        .collect()
}

fn hala_ode_foundation_frozen_cpu_baseline_diagnostics() -> Vec<HalaOdeDiagnosticRecord> {
    vec![HalaOdeDiagnosticRecord {
        code: "HALA_ODE_BASELINE_FROZEN".to_owned(),
        severity: "info".to_owned(),
        message:
            "foundation-frozen cpu baseline is ready for long-horizon regression and promotion comparisons"
                .to_owned(),
        context: diagnostic_integer_context(
            "baseline_metric_count",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_METRICS.len(),
        ),
    }]
}

fn safe_initial_step(t_span: (f64, f64), max_step: f64) -> f64 {
    let span = (t_span.1 - t_span.0).abs();
    let cap = if max_step.is_finite() && max_step > 0.0 {
        span.min(max_step)
    } else {
        span
    };
    if cap <= 0.0 {
        1.0e-6
    } else {
        (cap * 0.01).max(1.0e-12)
    }
}

fn adaptive_factor(err: f64) -> f64 {
    if err <= 0.0 {
        5.0
    } else {
        (0.9 * err.powf(-0.2)).clamp(0.2, 5.0)
    }
}

pub fn hala_ode_system_definition(
    system_id: &str,
    system_type: &str,
    n_vars: usize,
    parameter_names: &[&str],
    event_rule_names: &[&str],
) -> HalaOdeSystemDefinition {
    HalaOdeSystemDefinition {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        system_type: system_type.to_owned(),
        n_vars,
        parameter_names: strings_from_slice(parameter_names),
        event_rule_names: strings_from_slice(event_rule_names),
        integration_targets: strings_from_slice(&HALA_ODE_INTEGRATION_TARGETS),
        parameter_bindings: Vec::new(),
        event_rule_contracts: Vec::new(),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "dynamics_result_object_pack/system_definition_object",
    }
}

pub fn hala_ode_initial_value_specification(
    system_id: &str,
    t0: f64,
    state_labels: &[&str],
    y0: &[f64],
    source_tag: &str,
    consistent: bool,
) -> HalaOdeInitialValueSpecification {
    HalaOdeInitialValueSpecification {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        t0,
        state_labels: strings_from_slice(state_labels),
        y0: y0.to_vec(),
        source_tag: source_tag.to_owned(),
        consistent,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/initial_value_specification",
    }
}

fn hala_ode_canonical_solver_name(solver_name: &str) -> String {
    match solver_name.trim().to_ascii_lowercase().as_str() {
        "rk45" | "dopri54" => "dopri5".to_owned(),
        "dop853" | "dopr853" => "dopri853".to_owned(),
        other => other.to_owned(),
    }
}

fn hala_ode_default_error_control_profile(
    solver_name: &str,
    accepted_steps: usize,
    time_grid: &[f64],
) -> HalaOdeErrorControlProfile {
    let solver_key = hala_ode_canonical_solver_name(solver_name);
    let (method_family, step_controller, adaptive, dense_output) = match solver_key.as_str() {
        "rk4" => ("explicit_runge_kutta", "fixed_step", false, false),
        "dopri5" | "dopri853" | "verner65" => ("explicit_runge_kutta", "pid", true, true),
        "adams" => ("multistep_explicit", "predictor_corrector", true, true),
        "bdf" => ("multistep_implicit", "gustafsson", true, false),
        "radau" => ("implicit_runge_kutta", "newton_embedded", true, true),
        "sdirk" => ("implicit_runge_kutta", "gustafsson", true, true),
        "rosenbrock" => ("linearly_implicit", "gustafsson", true, true),
        _ => ("general_purpose", "standard", true, false),
    };

    let span = match (time_grid.first(), time_grid.last()) {
        (Some(start), Some(end)) => (end - start).max(0.0),
        _ => 0.0,
    };
    let average_step = if span > 0.0 {
        span / accepted_steps.max(1) as f64
    } else {
        0.0
    };
    let max_step = if span > 0.0 { span } else { 1.0 };

    HalaOdeErrorControlProfile {
        solver_name: solver_name.to_owned(),
        method_family: method_family.to_owned(),
        step_controller: step_controller.to_owned(),
        tolerance_mode: "scalar".to_owned(),
        error_norm_kind: "weighted_rms".to_owned(),
        rtol: 1.0e-6,
        atol: 1.0e-9,
        max_steps: accepted_steps.max(1).saturating_mul(8).max(32),
        initial_step: average_step,
        min_step: 0.0,
        max_step,
        adaptive,
        dense_output,
    }
}

pub fn hala_ode_step_trace_record(
    system_id: &str,
    solver_name: &str,
    solution: &OdeSolution,
    rejected_steps: usize,
    event_hits: usize,
) -> HalaOdeStepTraceRecord {
    let accepted_steps = solution.t.len().saturating_sub(1);
    HalaOdeStepTraceRecord {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        solver_name: solver_name.to_owned(),
        accepted_steps,
        rejected_steps,
        event_hits,
        time_grid: solution.t.clone(),
        state_preview: solution.y.clone(),
        error_control_profile: Some(hala_ode_default_error_control_profile(
            solver_name,
            accepted_steps,
            &solution.t,
        )),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/step_trace_record",
    }
}

pub fn hala_ode_result_archive_from_solution(
    system_definition: HalaOdeSystemDefinition,
    initial_values: HalaOdeInitialValueSpecification,
    solver_name: &str,
    solution: &OdeSolution,
    rejected_steps: usize,
    event_hits: usize,
    status: &str,
    message: &str,
) -> HalaOdeResultArchive {
    let step_trace = hala_ode_step_trace_record(
        &system_definition.system_id,
        solver_name,
        solution,
        rejected_steps,
        event_hits,
    );

    HalaOdeResultArchive {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_definition,
        initial_values,
        step_trace,
        status: status.to_owned(),
        message: message.to_owned(),
        workspace_targets: strings_from_slice(&HALA_ODE_INTEGRATION_TARGETS),
        diagnostics: Vec::new(),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "dynamics_result_object_pack/result_archive",
    }
}

pub fn hala_ode_event_object(
    system_id: &str,
    rule_name: &str,
    event_index: usize,
    t_event: f64,
    state_snapshot: &[f64],
    direction: &str,
    terminal: bool,
    source_tag: &str,
) -> HalaOdeEventObject {
    hala_ode_event_object_with_bracket(
        system_id,
        rule_name,
        event_index,
        t_event,
        state_snapshot,
        direction,
        terminal,
        source_tag,
        None,
        None,
        None,
    )
}

#[allow(clippy::too_many_arguments)]
pub fn hala_ode_event_object_with_bracket(
    system_id: &str,
    rule_name: &str,
    event_index: usize,
    t_event: f64,
    state_snapshot: &[f64],
    direction: &str,
    terminal: bool,
    source_tag: &str,
    bracket_start_time: Option<f64>,
    bracket_end_time: Option<f64>,
    location_method: Option<&str>,
) -> HalaOdeEventObject {
    HalaOdeEventObject {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        rule_name: rule_name.to_owned(),
        event_index,
        t_event,
        state_snapshot: state_snapshot.to_vec(),
        bracket_start_time,
        bracket_end_time,
        location_method: location_method
            .map(str::trim)
            .filter(|value| !value.is_empty())
            .map(str::to_owned),
        direction: hala_ode_event_direction(direction),
        terminal,
        source_tag: hala_ode_event_source_tag(rule_name, source_tag),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/event_object",
    }
}

pub fn hala_ode_root_location_record(
    system_id: &str,
    rule_name: &str,
    event_index: usize,
    bracket_start_time: f64,
    bracket_end_time: f64,
    located_time: f64,
    location_method: &str,
    direction: &str,
    terminal: bool,
    source_tag: &str,
) -> HalaOdeRootLocationRecord {
    HalaOdeRootLocationRecord {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        rule_name: rule_name.to_owned(),
        event_index,
        bracket_start_time,
        bracket_end_time,
        located_time,
        location_method: location_method.to_owned(),
        direction: hala_ode_event_direction(direction),
        terminal,
        source_tag: hala_ode_event_source_tag(rule_name, source_tag),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/root_location_record",
    }
}

#[allow(clippy::too_many_arguments)]
pub fn hala_ode_jump_state_pack(
    system_id: &str,
    rule_name: &str,
    event_index: usize,
    t_event: f64,
    pre_event_time: f64,
    post_event_time: f64,
    pre_event_state: &[f64],
    event_state: &[f64],
    post_event_state: &[f64],
    jump_applied: bool,
    terminal: bool,
    source_tag: &str,
) -> HalaOdeJumpStatePack {
    HalaOdeJumpStatePack {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_id.to_owned(),
        rule_name: rule_name.to_owned(),
        event_index,
        t_event,
        pre_event_time,
        post_event_time,
        pre_event_state: pre_event_state.to_vec(),
        event_state: event_state.to_vec(),
        post_event_state: post_event_state.to_vec(),
        jump_applied,
        terminal,
        source_tag: hala_ode_event_source_tag(rule_name, source_tag),
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/jump_state_pack",
    }
}

pub fn hala_ode_build_event_audit_report(
    system_definition: &HalaOdeSystemDefinition,
    step_trace: &HalaOdeStepTraceRecord,
    events: &[HalaOdeEventObject],
    diagnostics: &[HalaOdeDiagnosticRecord],
) -> HalaOdeEventAuditReport {
    let mut root_location_records = Vec::with_capacity(events.len());
    let mut jump_state_packs = Vec::with_capacity(events.len());

    for event in events {
        let (pre_index, post_index) =
            hala_ode_event_bracket_indices(&step_trace.time_grid, event.t_event);
        let pre_time = event
            .bracket_start_time
            .unwrap_or(step_trace.time_grid[pre_index]);
        let post_time = event.bracket_end_time.unwrap_or(step_trace.time_grid[post_index]);
        let tolerance = 1.0e-12 * f64::max(1.0, event.t_event.abs());
        let location_method = event
            .location_method
            .as_deref()
            .filter(|value| !value.trim().is_empty())
            .map(str::to_owned)
            .unwrap_or_else(|| {
                if (event.t_event - pre_time).abs() <= tolerance
                    || (event.t_event - post_time).abs() <= tolerance
                {
                    "sample_hit".to_owned()
                } else {
                    "brent_root".to_owned()
                }
            });
        let pre_state =
            hala_ode_step_trace_state_at_time(&step_trace.time_grid, &step_trace.state_preview, pre_time);
        let post_state = hala_ode_step_trace_state_at_time(
            &step_trace.time_grid,
            &step_trace.state_preview,
            post_time,
        );

        root_location_records.push(hala_ode_root_location_record(
            &system_definition.system_id,
            &event.rule_name,
            event.event_index,
            pre_time,
            post_time,
            event.t_event,
            &location_method,
            &event.direction,
            event.terminal,
            &event.source_tag,
        ));
        jump_state_packs.push(hala_ode_jump_state_pack(
            &system_definition.system_id,
            &event.rule_name,
            event.event_index,
            event.t_event,
            pre_time,
            post_time,
            &pre_state,
            &event.state_snapshot,
            &post_state,
            false,
            event.terminal,
            &event.source_tag,
        ));
    }

    let terminal_event_count = events.iter().filter(|event| event.terminal).count();
    let mut report_diagnostics = diagnostics.to_vec();
    if events.is_empty() {
        report_diagnostics.push(HalaOdeDiagnosticRecord {
            code: "HALA_ODE_EVENT_AUDIT_EMPTY".to_owned(),
            severity: "info".to_owned(),
            message: "event audit report was emitted with zero event hits for this solve"
                .to_owned(),
            context: diagnostic_context(&[
                (
                    "solver_name",
                    HalaOdeDiagnosticContextValue::Text(step_trace.solver_name.clone()),
                ),
                (
                    "event_hits",
                    HalaOdeDiagnosticContextValue::Integer(step_trace.event_hits as i64),
                ),
            ]),
        });
    } else {
        let location_methods = root_location_records
            .iter()
            .map(|record| record.location_method.as_str())
            .collect::<Vec<_>>();
        let rule_names = events
            .iter()
            .map(|event| event.rule_name.as_str())
            .collect::<Vec<_>>();
        report_diagnostics.extend([
            HalaOdeDiagnosticRecord {
                code: "HALA_ODE_EVENT_OBJECTS_READY".to_owned(),
                severity: "info".to_owned(),
                message: "event hits have been normalized into formal event objects".to_owned(),
                context: diagnostic_context(&[
                    (
                        "event_count",
                        HalaOdeDiagnosticContextValue::Integer(events.len() as i64),
                    ),
                    (
                        "terminal_event_count",
                        HalaOdeDiagnosticContextValue::Integer(terminal_event_count as i64),
                    ),
                    (
                        "rule_names",
                        HalaOdeDiagnosticContextValue::TextList(strings_from_slice(&rule_names)),
                    ),
                ]),
            },
            HalaOdeDiagnosticRecord {
                code: "HALA_ODE_ROOT_LOCATION_RECORDS_READY".to_owned(),
                severity: "info".to_owned(),
                message:
                    "root-location records preserve the event bracketing interval and location method"
                        .to_owned(),
                context: diagnostic_context(&[(
                    "location_methods",
                    HalaOdeDiagnosticContextValue::TextList(strings_from_slice(
                        &location_methods,
                    )),
                )]),
            },
            HalaOdeDiagnosticRecord {
                code: "HALA_ODE_JUMP_STATE_PACKS_READY".to_owned(),
                severity: "info".to_owned(),
                message: "jump-state packs preserve pre-event, event, and post-event snapshots"
                    .to_owned(),
                context: diagnostic_context(&[(
                    "jump_applied",
                    HalaOdeDiagnosticContextValue::Bool(
                        jump_state_packs.iter().any(|item| item.jump_applied),
                    ),
                )]),
            },
        ]);
    }

    HalaOdeEventAuditReport {
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        system_id: system_definition.system_id.clone(),
        solver_name: step_trace.solver_name.clone(),
        event_count: events.len(),
        terminal_event_count,
        event_objects: events.to_vec(),
        root_location_records,
        jump_state_packs,
        diagnostics: report_diagnostics,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        asset_path: "time_advance_event_cache_pack/event_audit_report",
    }
}

pub fn hala_ode_dynamics_result_object_pack(
    system_definition: &HalaOdeSystemDefinition,
    result_archive: &HalaOdeResultArchive,
) -> HalaOdeDynamicsResultObjectPack {
    assert_eq!(
        result_archive.system_definition,
        *system_definition,
        "dynamics_result_object_pack.result_archive.system_definition must match dynamics_result_object_pack.system_definition"
    );
    assert_eq!(
        result_archive.workspace_targets,
        system_definition.integration_targets,
        "dynamics_result_object_pack.integration_targets must match result_archive.workspace_targets"
    );

    HalaOdeDynamicsResultObjectPack {
        system_definition: system_definition.clone(),
        result_archive: result_archive.clone(),
        integration_targets: system_definition.integration_targets.clone(),
        contained_assets: strings_from_slice(&HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS),
        pack_id: HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH,
    }
}

pub fn hala_ode_dynamics_result_object_pack_from_solution(
    system_definition: &HalaOdeSystemDefinition,
    initial_values: &HalaOdeInitialValueSpecification,
    solver_name: &str,
    solution: &OdeSolution,
    rejected_steps: usize,
    event_hits: usize,
    status: &str,
    message: &str,
) -> HalaOdeDynamicsResultObjectPack {
    let result_archive = hala_ode_result_archive_from_solution(
        system_definition.clone(),
        initial_values.clone(),
        solver_name,
        solution,
        rejected_steps,
        event_hits,
        status,
        message,
    );
    hala_ode_dynamics_result_object_pack(system_definition, &result_archive)
}

pub fn hala_ode_time_advance_event_cache_pack(
    initial_values: &HalaOdeInitialValueSpecification,
    step_trace: &HalaOdeStepTraceRecord,
    event_audit_report: &HalaOdeEventAuditReport,
    integration_targets: &[String],
) -> HalaOdeTimeAdvanceEventCachePack {
    assert_eq!(
        step_trace.system_id,
        initial_values.system_id,
        "time_advance_event_cache_pack.step_trace.system_id must match time_advance_event_cache_pack.initial_values.system_id"
    );
    assert_eq!(
        event_audit_report.system_id,
        initial_values.system_id,
        "time_advance_event_cache_pack.event_audit_report.system_id must match time_advance_event_cache_pack.initial_values.system_id"
    );

    HalaOdeTimeAdvanceEventCachePack {
        initial_values: initial_values.clone(),
        step_trace: step_trace.clone(),
        event_audit_report: event_audit_report.clone(),
        integration_targets: integration_targets.to_vec(),
        contained_assets: strings_from_slice(&HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS),
        pack_id: HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH,
    }
}

pub fn hala_ode_time_advance_event_cache_pack_from_solution(
    system_definition: &HalaOdeSystemDefinition,
    initial_values: &HalaOdeInitialValueSpecification,
    solver_name: &str,
    solution: &OdeSolution,
    rejected_steps: usize,
    event_hits: usize,
    events: &[HalaOdeEventObject],
    diagnostics: &[HalaOdeDiagnosticRecord],
) -> HalaOdeTimeAdvanceEventCachePack {
    assert_eq!(
        initial_values.system_id,
        system_definition.system_id,
        "time_advance_event_cache_pack.initial_values.system_id must match time_advance_event_cache_pack.system_definition.system_id"
    );
    let step_trace = hala_ode_step_trace_record(
        &system_definition.system_id,
        solver_name,
        solution,
        rejected_steps,
        event_hits,
    );
    let event_audit_report =
        hala_ode_build_event_audit_report(system_definition, &step_trace, events, diagnostics);
    hala_ode_time_advance_event_cache_pack(
        initial_values,
        &step_trace,
        &event_audit_report,
        &system_definition.integration_targets,
    )
}

pub fn hala_ode_workspace_records(
    system_definition: &HalaOdeSystemDefinition,
    initial_values: &HalaOdeInitialValueSpecification,
    step_trace: &HalaOdeStepTraceRecord,
    event_audit_report: &HalaOdeEventAuditReport,
    result_archive: &HalaOdeResultArchive,
) -> Vec<Value> {
    assert_eq!(
        result_archive.system_definition,
        *system_definition,
        "workspace_records.result_archive.system_definition must match workspace_records.system_definition"
    );
    assert_eq!(
        result_archive.initial_values,
        *initial_values,
        "workspace_records.result_archive.initial_values must match workspace_records.initial_values"
    );
    assert_eq!(
        result_archive.step_trace, *step_trace,
        "workspace_records.result_archive.step_trace must match workspace_records.step_trace"
    );
    assert_eq!(
        event_audit_report.system_id,
        system_definition.system_id,
        "workspace_records.event_audit_report.system_id must match workspace_records.system_definition.system_id"
    );

    let dynamics_pack = hala_ode_dynamics_result_object_pack(system_definition, result_archive);
    let time_pack = hala_ode_time_advance_event_cache_pack(
        initial_values,
        step_trace,
        event_audit_report,
        &system_definition.integration_targets,
    );

    vec![
        dynamics_result_object_pack_to_json(&dynamics_pack),
        time_advance_event_cache_pack_to_json(&time_pack),
        system_definition_to_json(system_definition),
        initial_values_to_json(initial_values),
        step_trace_to_json(step_trace),
        event_audit_report_to_json(event_audit_report),
        result_archive_to_json(result_archive),
    ]
}

pub fn hala_ode_validate_runtime_workspace_bundle<'a>(
    bundle: &'a HalaOdeRuntimeWorkspaceBundle,
) -> Result<&'a HalaOdeRuntimeWorkspaceBundle, String> {
    if bundle.dynamics_result_object_pack.integration_targets
        != bundle.time_advance_event_cache_pack.integration_targets
    {
        return Err(
            "runtime_workspace_bundle.integration_targets must match across runtime packs"
                .to_owned(),
        );
    }
    if bundle
        .time_advance_event_cache_pack
        .initial_values
        .system_id
        != bundle
            .dynamics_result_object_pack
            .system_definition
            .system_id
    {
        return Err(
            "runtime_workspace_bundle.initial_values.system_id must match dynamics_result_object_pack.system_definition.system_id"
                .to_owned(),
        );
    }
    if bundle.dynamics_result_object_pack.result_archive.step_trace
        != bundle.time_advance_event_cache_pack.step_trace
    {
        return Err(
            "runtime_workspace_bundle.step_trace must match dynamics_result_object_pack.result_archive.step_trace"
                .to_owned(),
        );
    }
    if bundle
        .dynamics_result_object_pack
        .result_archive
        .initial_values
        != bundle.time_advance_event_cache_pack.initial_values
    {
        return Err(
            "runtime_workspace_bundle.initial_values must match dynamics_result_object_pack.result_archive.initial_values"
                .to_owned(),
        );
    }
    if bundle.bundle_id != HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID {
        return Err(format!(
            "runtime_workspace_bundle.bundle_id must equal {}",
            HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID
        ));
    }
    if bundle.workspace_entry != bundle.dynamics_result_object_pack.workspace_entry
        || bundle.workspace_entry != bundle.time_advance_event_cache_pack.workspace_entry
    {
        return Err(
            "runtime_workspace_bundle.workspace_entry must match runtime pack workspace_entry"
                .to_owned(),
        );
    }
    if bundle.scheduler_entry != bundle.dynamics_result_object_pack.scheduler_entry
        || bundle.scheduler_entry != bundle.time_advance_event_cache_pack.scheduler_entry
    {
        return Err(
            "runtime_workspace_bundle.scheduler_entry must match runtime pack scheduler_entry"
                .to_owned(),
        );
    }
    if bundle.project_entry != bundle.dynamics_result_object_pack.project_entry
        || bundle.project_entry != bundle.time_advance_event_cache_pack.project_entry
    {
        return Err(
            "runtime_workspace_bundle.project_entry must match runtime pack project_entry"
                .to_owned(),
        );
    }
    if bundle.schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION {
        return Err(
            "runtime_workspace_bundle.schema_version must equal the frozen ODE object schema version"
                .to_owned(),
        );
    }
    if bundle.version_tag != HALA_ODE_OBJECT_VERSION_TAG {
        return Err(
            "runtime_workspace_bundle.version_tag must equal the frozen ODE version tag".to_owned(),
        );
    }
    if bundle.asset_path != HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH {
        return Err(format!(
            "runtime_workspace_bundle.asset_path must equal the frozen asset path {}",
            HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH
        ));
    }
    Ok(bundle)
}

pub fn hala_ode_runtime_workspace_bundle(
    dynamics_result_object_pack: &HalaOdeDynamicsResultObjectPack,
    time_advance_event_cache_pack: &HalaOdeTimeAdvanceEventCachePack,
) -> HalaOdeRuntimeWorkspaceBundle {
    let bundle = HalaOdeRuntimeWorkspaceBundle {
        dynamics_result_object_pack: dynamics_result_object_pack.clone(),
        time_advance_event_cache_pack: time_advance_event_cache_pack.clone(),
        bundle_id: HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID,
        workspace_entry: dynamics_result_object_pack.workspace_entry.clone(),
        scheduler_entry: dynamics_result_object_pack.scheduler_entry.clone(),
        project_entry: dynamics_result_object_pack.project_entry.clone(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH,
    };

    hala_ode_validate_runtime_workspace_bundle(&bundle)
        .expect("runtime workspace bundle should stay aligned with the formal result packs");
    bundle
}

#[allow(clippy::too_many_arguments)]
pub fn hala_ode_runtime_workspace_bundle_from_solution(
    system_definition: &HalaOdeSystemDefinition,
    initial_values: &HalaOdeInitialValueSpecification,
    solver_name: &str,
    solution: &OdeSolution,
    rejected_steps: usize,
    event_hits: usize,
    status: &str,
    message: &str,
    events: &[HalaOdeEventObject],
    diagnostics: &[HalaOdeDiagnosticRecord],
) -> HalaOdeRuntimeWorkspaceBundle {
    let dynamics_pack = hala_ode_dynamics_result_object_pack_from_solution(
        system_definition,
        initial_values,
        solver_name,
        solution,
        rejected_steps,
        event_hits,
        status,
        message,
    );
    let time_pack = hala_ode_time_advance_event_cache_pack_from_solution(
        system_definition,
        initial_values,
        solver_name,
        solution,
        rejected_steps,
        event_hits,
        events,
        diagnostics,
    );
    hala_ode_runtime_workspace_bundle(&dynamics_pack, &time_pack)
}

pub fn hala_ode_ivp_teaching_sample() -> HalaOdeIvpTeachingSample {
    let parameter_bindings = vec![HalaOdeParameterBinding {
        parameter_name: "decay_rate".to_owned(),
        parameter_value: 1.0,
        source_tag: "teaching_sample".to_owned(),
        role: "model_parameter".to_owned(),
    }];
    let event_rule_contracts = vec![HalaOdeEventRuleContract {
        rule_name: "threshold_crossing".to_owned(),
        direction: "falling".to_owned(),
        terminal: false,
        enabled: true,
        source_tag: "teaching_sample".to_owned(),
    }];
    let error_control_profile = HalaOdeErrorControlProfile {
        solver_name: "dopri5".to_owned(),
        method_family: "explicit_runge_kutta".to_owned(),
        step_controller: "pid".to_owned(),
        tolerance_mode: "scalar".to_owned(),
        error_norm_kind: "weighted_rms".to_owned(),
        rtol: 1.0e-6,
        atol: 1.0e-9,
        max_steps: 512,
        initial_step: 0.1,
        min_step: 0.0,
        max_step: 0.5,
        adaptive: true,
        dense_output: true,
    };
    let diagnostics = vec![
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_SAMPLE_READY".to_owned(),
            severity: "info".to_owned(),
            message: "ode ivp teaching sample assets are ready for frozen-stage validation"
                .to_owned(),
            context: diagnostic_text_context("sample_id", "ivp_teaching_sample"),
        },
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_DIAGNOSTIC_TAGS_FROZEN".to_owned(),
            severity: "info".to_owned(),
            message: "teaching sample uses the shared runtime diagnostic tags and error model"
                .to_owned(),
            context: diagnostic_text_list_context("diagnostic_tags", &HALA_ODE_DIAGNOSTIC_TAGS),
        },
    ];
    let solution = OdeSolution {
        t: vec![0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0],
        y: vec![
            vec![1.0],
            vec![0.6065306597],
            vec![0.3678794412],
            vec![0.2231301601],
            vec![0.1353352832],
            vec![0.0820849986],
            vec![0.0497870684],
        ],
        nfev: 0,
        success: true,
    };

    let mut system_definition = hala_ode_system_definition(
        "teaching.ivp.exponential_decay",
        "explicit_ode",
        1,
        &["decay_rate"],
        &["threshold_crossing"],
    );
    system_definition.parameter_bindings = parameter_bindings.clone();
    system_definition.event_rule_contracts = event_rule_contracts.clone();

    let initial_values = hala_ode_initial_value_specification(
        "teaching.ivp.exponential_decay",
        0.0,
        &["y"],
        &[1.0],
        "teaching_sample",
        true,
    );

    let mut step_trace =
        hala_ode_step_trace_record("teaching.ivp.exponential_decay", "dopri5", &solution, 0, 0);
    step_trace.error_control_profile = Some(error_control_profile.clone());

    let mut result_archive = hala_ode_result_archive_from_solution(
        system_definition.clone(),
        initial_values.clone(),
        "dopri5",
        &solution,
        0,
        0,
        "success",
        "teaching sample freezes the official ivp object flow from system definition through result archive without ad hoc scripts",
    );
    result_archive.step_trace = step_trace.clone();
    result_archive.diagnostics = diagnostics.clone();

    HalaOdeIvpTeachingSample {
        pack_id: "ode_ivp_teaching_sample_pack".to_owned(),
        sample_id: "ivp_teaching_sample".to_owned(),
        scenario: "ODE IVP teaching example".to_owned(),
        workflow_id: "teaching_example_delivery".to_owned(),
        reference_profile: "matlab_ode_suite_workflow_reference".to_owned(),
        public: true,
        required_gate_ids: strings_from_slice(&[
            "functional_object_coverage",
            "workflow_coverage",
            "teaching_and_reproduction_error",
        ]),
        expected_diagnostic_tags: strings_from_slice(&HALA_ODE_DIAGNOSTIC_TAGS),
        system_definition,
        initial_values,
        step_trace,
        result_archive,
        diagnostics,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: "teaching_samples/ivp_teaching_sample",
    }
}

pub fn hala_ode_bvp_shooting_method_reproduction() -> HalaOdeBvpShootingMethodReproduction {
    let parameter_bindings = vec![
        HalaOdeParameterBinding {
            parameter_name: "initial_slope".to_owned(),
            parameter_value: 1.0,
            source_tag: "research_reproduction".to_owned(),
            role: "model_parameter".to_owned(),
        },
        HalaOdeParameterBinding {
            parameter_name: "angular_frequency".to_owned(),
            parameter_value: 1.0,
            source_tag: "research_reproduction".to_owned(),
            role: "model_parameter".to_owned(),
        },
        HalaOdeParameterBinding {
            parameter_name: "target_boundary".to_owned(),
            parameter_value: 1.0,
            source_tag: "research_reproduction".to_owned(),
            role: "model_parameter".to_owned(),
        },
    ];
    let event_rule_contracts = vec![HalaOdeEventRuleContract {
        rule_name: "target_mismatch_checkpoint".to_owned(),
        direction: "any".to_owned(),
        terminal: false,
        enabled: true,
        source_tag: "research_reproduction".to_owned(),
    }];
    let error_control_profile = HalaOdeErrorControlProfile {
        solver_name: "radau".to_owned(),
        method_family: "implicit_runge_kutta".to_owned(),
        step_controller: "newton_embedded".to_owned(),
        tolerance_mode: "scalar".to_owned(),
        error_norm_kind: "weighted_rms".to_owned(),
        rtol: 1.0e-7,
        atol: 1.0e-9,
        max_steps: 256,
        initial_step: 0.05,
        min_step: 0.0,
        max_step: 0.5,
        adaptive: true,
        dense_output: true,
    };
    let diagnostics = vec![
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_SAMPLE_READY".to_owned(),
            severity: "info".to_owned(),
            message:
                "bvp shooting-method reproduction assets are ready for frozen-stage validation"
                    .to_owned(),
            context: diagnostic_text_context("sample_id", "bvp_shooting_method_reproduction"),
        },
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_REFERENCE_SCOPE".to_owned(),
            severity: "info".to_owned(),
            message:
                "research reproduction uses sundials only as an interpretation threshold reference"
                    .to_owned(),
            context: diagnostic_text_context(
                "reference_profile",
                "sundials_result_interpretation_threshold",
            ),
        },
    ];
    let solution = OdeSolution {
        t: vec![0.0, 0.3926990817, 0.7853981634, 1.1780972451, 1.5707963268],
        y: vec![
            vec![0.0, 1.0],
            vec![0.3826834324, 0.9238795325],
            vec![0.7071067812, 0.7071067812],
            vec![0.9238795325, 0.3826834324],
            vec![1.0, 0.0],
        ],
        nfev: 0,
        success: true,
    };

    let mut system_definition = hala_ode_system_definition(
        "research.bvp.shooting_harmonic",
        "shooting_ivp_proxy",
        2,
        &["initial_slope", "angular_frequency", "target_boundary"],
        &["target_mismatch_checkpoint"],
    );
    system_definition.parameter_bindings = parameter_bindings.clone();
    system_definition.event_rule_contracts = event_rule_contracts.clone();

    let initial_values = hala_ode_initial_value_specification(
        "research.bvp.shooting_harmonic",
        0.0,
        &["y", "dy_dt"],
        &[0.0, 1.0],
        "research_reproduction",
        true,
    );

    let mut step_trace =
        hala_ode_step_trace_record("research.bvp.shooting_harmonic", "radau", &solution, 1, 0);
    step_trace.error_control_profile = Some(error_control_profile.clone());

    let mut result_archive = hala_ode_result_archive_from_solution(
        system_definition.clone(),
        initial_values.clone(),
        "radau",
        &solution,
        1,
        0,
        "success",
        "shooting-method reproduction keeps the ivp trace and result packaging in the self-hosted hala object path",
    );
    result_archive.step_trace = step_trace.clone();
    result_archive.diagnostics = diagnostics.clone();

    HalaOdeBvpShootingMethodReproduction {
        pack_id: "ode_shooting_method_research_pack".to_owned(),
        sample_id: "bvp_shooting_method_reproduction".to_owned(),
        scenario: "BVP and shooting method research reproduction".to_owned(),
        workflow_id: "shooting_method_reproduction".to_owned(),
        reference_profile: "sundials_result_interpretation_threshold".to_owned(),
        public: true,
        required_gate_ids: strings_from_slice(&[
            "functional_object_coverage",
            "workflow_coverage",
            "teaching_and_reproduction_error",
        ]),
        expected_diagnostic_tags: strings_from_slice(&HALA_ODE_DIAGNOSTIC_TAGS),
        system_definition,
        initial_values,
        step_trace,
        result_archive,
        diagnostics,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: "research_samples/bvp_shooting_method_reproduction",
    }
}

pub fn hala_ode_industrial_operating_condition_regression_pack(
) -> HalaOdeIndustrialOperatingConditionRegressionPack {
    let parameter_bindings = vec![
        HalaOdeParameterBinding {
            parameter_name: "feed_rate".to_owned(),
            parameter_value: 1.0,
            source_tag: "industrial_regression_pack".to_owned(),
            role: "model_parameter".to_owned(),
        },
        HalaOdeParameterBinding {
            parameter_name: "cooling_gain".to_owned(),
            parameter_value: 0.85,
            source_tag: "industrial_regression_pack".to_owned(),
            role: "model_parameter".to_owned(),
        },
        HalaOdeParameterBinding {
            parameter_name: "trip_temperature".to_owned(),
            parameter_value: 344.0,
            source_tag: "industrial_regression_pack".to_owned(),
            role: "model_parameter".to_owned(),
        },
    ];
    let event_rule_contracts = vec![
        HalaOdeEventRuleContract {
            rule_name: "temperature_trip".to_owned(),
            direction: "rising".to_owned(),
            terminal: true,
            enabled: true,
            source_tag: "industrial_regression_pack".to_owned(),
        },
        HalaOdeEventRuleContract {
            rule_name: "settling_window".to_owned(),
            direction: "any".to_owned(),
            terminal: false,
            enabled: true,
            source_tag: "industrial_regression_pack".to_owned(),
        },
    ];
    let error_control_profile = HalaOdeErrorControlProfile {
        solver_name: "bdf".to_owned(),
        method_family: "multistep_implicit".to_owned(),
        step_controller: "gustafsson".to_owned(),
        tolerance_mode: "scalar".to_owned(),
        error_norm_kind: "weighted_rms".to_owned(),
        rtol: 1.0e-6,
        atol: 1.0e-8,
        max_steps: 1024,
        initial_step: 0.02,
        min_step: 0.0,
        max_step: 0.5,
        adaptive: true,
        dense_output: false,
    };
    let diagnostics = vec![
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_SAMPLE_READY".to_owned(),
            severity: "info".to_owned(),
            message:
                "industrial operating-condition regression pack is ready for frozen-stage validation"
                    .to_owned(),
            context: diagnostic_text_context(
                "sample_id",
                "industrial_operating_condition_regression_pack",
            ),
        },
        HalaOdeSampleDiagnostic {
            code: "HALA_ODE_EVENT_RULES_FROZEN".to_owned(),
            severity: "info".to_owned(),
            message:
                "industrial regression pack freezes event-rule loading and terminal event interpretation"
                    .to_owned(),
            context: diagnostic_text_list_context(
                "event_rule_names",
                &["temperature_trip", "settling_window"],
            ),
        },
    ];
    let solution = OdeSolution {
        t: vec![0.0, 0.2, 0.5, 1.0, 2.0, 2.7],
        y: vec![
            vec![0.92, 318.0, 0.35],
            vec![0.88, 321.4, 0.39],
            vec![0.83, 326.1, 0.44],
            vec![0.77, 332.8, 0.52],
            vec![0.71, 340.6, 0.67],
            vec![0.69, 344.0, 0.81],
        ],
        nfev: 0,
        success: true,
    };

    let mut system_definition = hala_ode_system_definition(
        "industrial.evented.cstr_operating_window",
        "stiff_evented_ode",
        3,
        &["feed_rate", "cooling_gain", "trip_temperature"],
        &["temperature_trip", "settling_window"],
    );
    system_definition.parameter_bindings = parameter_bindings.clone();
    system_definition.event_rule_contracts = event_rule_contracts.clone();

    let initial_values = hala_ode_initial_value_specification(
        "industrial.evented.cstr_operating_window",
        0.0,
        &["reactant_fraction", "reactor_temperature", "cooling_duty"],
        &[0.92, 318.0, 0.35],
        "industrial_regression_pack",
        true,
    );

    let mut step_trace = hala_ode_step_trace_record(
        "industrial.evented.cstr_operating_window",
        "bdf",
        &solution,
        1,
        1,
    );
    step_trace.error_control_profile = Some(error_control_profile.clone());

    let mut result_archive = hala_ode_result_archive_from_solution(
        system_definition.clone(),
        initial_values.clone(),
        "bdf",
        &solution,
        1,
        1,
        "event_terminal",
        "industrial regression pack captures the terminal protection event in the formal step trace and result archive path",
    );
    result_archive.step_trace = step_trace.clone();
    result_archive.diagnostics = diagnostics.clone();

    HalaOdeIndustrialOperatingConditionRegressionPack {
        pack_id: "industrial_operating_condition_regression_pack".to_owned(),
        sample_id: "industrial_operating_condition_regression_pack".to_owned(),
        scenario: "Industrial operating-condition regression pack".to_owned(),
        workflow_id: "event_rule_loading".to_owned(),
        reference_profile: "simulink_solver_capability_threshold".to_owned(),
        public: true,
        required_gate_ids: strings_from_slice(&[
            "functional_object_coverage",
            "workflow_coverage",
            "frozen_baseline_throughput",
        ]),
        expected_diagnostic_tags: strings_from_slice(&HALA_ODE_DIAGNOSTIC_TAGS),
        system_definition,
        initial_values,
        step_trace,
        result_archive,
        diagnostics,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_ODE_PROJECT_ENTRY.to_owned(),
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: "regression_samples/industrial_operating_condition_regression_pack",
    }
}

pub fn hala_ode_foundation_packet() -> HalaOdeFoundationPacket {
    HalaOdeFoundationPacket {
        packet: HALA_ODE_FOUNDATION_PACKET,
        stage: HalaOdeStage::FoundationFrozen,
        version_semantics: HALA_ODE_OBJECT_VERSION_TAG,
        frozen_objects: &HALA_ODE_FROZEN_OBJECTS,
        public_capabilities: &HALA_ODE_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES,
        internal_validation_only_capabilities: &HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contracts: &HALA_ODE_CAPABILITY_CONTRACTS,
        workflow_service_bindings: &HALA_ODE_WORKFLOW_SERVICE_BINDINGS,
        shared_foundation_alignment: HALA_ODE_SHARED_FOUNDATION_ALIGNMENT,
        shared_foundation_reuse_points: &HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS,
        foundation_backflow_targets: &HALA_ODE_FOUNDATION_BACKFLOW_TARGETS,
        backflow_contract_asset: HALA_ODE_BACKFLOW_CONTRACT_ASSET,
        formal_objects: &HALA_ODE_FORMAL_OBJECTS,
        formal_asset_packs: &HALA_ODE_FORMAL_ASSET_PACKS,
        workflows: &HALA_ODE_WORKFLOWS,
        acceptance_gates: &HALA_ODE_ACCEPTANCE_GATES,
        template_assets: &HALA_ODE_TEMPLATE_ASSETS,
        stage_deliverables: &HALA_ODE_STAGE_DELIVERABLES,
        external_bridges: &HALA_ODE_EXTERNAL_BRIDGES,
        runtime_alignment: &HALA_ODE_RUNTIME_ALIGNMENT,
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        reference_profiles: &HALA_ODE_REFERENCE_PROFILES,
        diagnostic_tags: &HALA_ODE_DIAGNOSTIC_TAGS,
    }
}

pub fn hala_ode_foundation_frozen_cpu_baseline() -> HalaOdeFoundationFrozenCpuBaseline {
    let baseline = HalaOdeFoundationFrozenCpuBaseline {
        packet: HALA_ODE_CPU_BASELINE_PACKET,
        stage: HalaOdeStage::FoundationFrozen,
        asset_path: HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET,
        reference_profile: HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_REFERENCE_PROFILE,
        runtime_alignment: &HALA_ODE_RUNTIME_ALIGNMENT,
        baseline_metrics: &HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_METRICS,
        diagnostics: hala_ode_foundation_frozen_cpu_baseline_diagnostics(),
    };

    hala_ode_validate_foundation_frozen_cpu_baseline(&baseline).expect(
        "built-in ODE foundation frozen cpu baseline should stay aligned with the frozen contract",
    );
    baseline
}

pub fn hala_ode_hardware_promotion_evaluation() -> HalaOdeHardwarePromotionEvaluation {
    let evaluation = HalaOdeHardwarePromotionEvaluation {
        packet: HALA_ODE_HARDWARE_EVALUATION_PACKET,
        stage: HalaOdeStage::FoundationFrozen,
        asset_path: HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET,
        exit_rule: HALA_ODE_HARDWARE_PROMOTION_EVALUATION_EXIT_RULE,
        promotion_candidates: &HALA_ODE_HARDWARE_PROMOTION_CANDIDATES,
        runtime_alignment: &HALA_ODE_RUNTIME_ALIGNMENT,
    };

    hala_ode_validate_hardware_promotion_evaluation(&evaluation).expect(
        "built-in ODE hardware promotion evaluation should stay aligned with the frozen contract",
    );
    evaluation
}

pub fn hala_ode_foundation_backflow_contract() -> HalaOdeFoundationBackflowContract {
    let (coverage_ratio, _) = ode_shared_foundation_backflow_coverage();
    let contract = HalaOdeFoundationBackflowContract {
        packet: HALA_ODE_BACKFLOW_CONTRACT_PACKET,
        topic: HALA_ODE_BACKFLOW_TOPIC,
        stage: HalaOdeStage::FoundationFrozen,
        version_semantics: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_BACKFLOW_CONTRACT_ASSET,
        foundation_freeze_ready: coverage_ratio == 1.0,
        writeback_rule: HALA_ODE_BACKFLOW_WRITEBACK_RULE,
        shared_foundation_reuse_points: &HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS,
        foundation_backflow_targets: &HALA_ODE_FOUNDATION_BACKFLOW_TARGETS,
        required_reuse_kinds: &HALA_ODE_REQUIRED_REUSE_KINDS,
        workflow_relationships: &HALA_ODE_WORKFLOWS,
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        shared_foundation_alignment: HALA_ODE_SHARED_FOUNDATION_ALIGNMENT,
        external_bridges: &HALA_ODE_EXTERNAL_BRIDGES,
        supporting_assets: &HALA_ODE_BACKFLOW_SUPPORTING_ASSETS,
    };

    hala_ode_validate_foundation_backflow_contract(&contract).expect(
        "built-in ODE foundation backflow contract should stay aligned with the frozen contract",
    );
    contract
}

fn hala_ode_acceptance_public_sample_id(asset_path: &'static str) -> &'static str {
    asset_path
        .rsplit('/')
        .next()
        .unwrap_or(asset_path)
        .trim_end_matches(".json")
}

fn ode_json_string_array(value: &Value) -> Vec<String> {
    value
        .as_array()
        .expect("JSON value should stay an array of strings")
        .iter()
        .map(|entry| {
            entry
                .as_str()
                .expect("JSON array entry should stay a string")
                .to_owned()
        })
        .collect()
}

fn ode_slice_to_strings(values: &[&str]) -> Vec<String> {
    values.iter().map(|value| (*value).to_owned()).collect()
}

fn ode_expected_public_sample_ids() -> Vec<&'static str> {
    HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS
        .iter()
        .map(|asset_path| hala_ode_acceptance_public_sample_id(asset_path))
        .collect()
}

fn ode_require_nonempty_text(value: &str, field_name: &str) -> Result<(), String> {
    if value.trim().is_empty() {
        return Err(format!("{field_name} must not be empty"));
    }
    Ok(())
}

fn hala_ode_validate_performance_metric<'a>(
    metric: &'a HalaOdePerformanceMetric,
) -> Result<&'a HalaOdePerformanceMetric, String> {
    ode_require_nonempty_text(metric.metric_id, "metric.metric_id")?;
    if !metric.value.is_finite() || metric.value <= 0.0 {
        return Err("metric.value must be positive and finite".to_owned());
    }
    ode_require_nonempty_text(metric.unit, "metric.unit")?;
    ode_require_nonempty_text(metric.solver_name, "metric.solver_name")?;
    ode_require_nonempty_text(metric.device, "metric.device")?;
    if !HALA_ODE_WORKFLOWS
        .iter()
        .any(|workflow| workflow.workflow_id == metric.workflow_id)
    {
        return Err("metric.workflow_id must match a frozen ODE workflow".to_owned());
    }
    Ok(metric)
}

fn hala_ode_validate_promotion_candidate<'a>(
    candidate: &'a HalaOdePromotionCandidate,
    baseline_metric_values: &BTreeMap<&'static str, f64>,
) -> Result<&'a HalaOdePromotionCandidate, String> {
    ode_require_nonempty_text(candidate.lane, "candidate.lane")?;
    ode_require_nonempty_text(candidate.baseline_metric_id, "candidate.baseline_metric_id")?;
    if !candidate.baseline_value.is_finite() || candidate.baseline_value <= 0.0 {
        return Err("candidate.baseline_value must be positive and finite".to_owned());
    }
    if !candidate.candidate_value.is_finite() || candidate.candidate_value <= 0.0 {
        return Err("candidate.candidate_value must be positive and finite".to_owned());
    }
    ode_require_nonempty_text(
        candidate.promotion_condition,
        "candidate.promotion_condition",
    )?;
    ode_require_nonempty_text(candidate.user_workflow, "candidate.user_workflow")?;

    let Some(expected_baseline_value) = baseline_metric_values
        .get(candidate.baseline_metric_id)
        .copied()
    else {
        return Err(
            "candidate.baseline_metric_id must refer to a frozen baseline metric".to_owned(),
        );
    };

    if candidate.baseline_value != expected_baseline_value {
        return Err(
            "candidate.baseline_value must match the referenced frozen baseline metric value"
                .to_owned(),
        );
    }
    if candidate.candidate_value <= candidate.baseline_value {
        return Err("candidate.candidate_value must exceed candidate.baseline_value".to_owned());
    }
    if !HALA_ODE_WORKFLOWS
        .iter()
        .any(|workflow| workflow.workflow_id == candidate.user_workflow)
    {
        return Err("candidate.user_workflow must match a frozen ODE workflow".to_owned());
    }

    Ok(candidate)
}

fn ode_expected_required_reuse_kinds() -> Vec<&'static str> {
    let mut required_reuse_kinds = HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .map(|point| point.reuse_kind)
        .collect::<Vec<_>>();
    required_reuse_kinds.sort_unstable();
    required_reuse_kinds.dedup();
    required_reuse_kinds
}

fn ode_shared_foundation_backflow_coverage() -> (f64, Vec<HalaOdeSharedFoundationReusePoint>) {
    let ready_reuse_points = HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .copied()
        .filter(|point| {
            point.required_objects.iter().all(|required_object| {
                HALA_ODE_FORMAL_OBJECTS
                    .iter()
                    .any(|formal_object| formal_object.object_id == *required_object)
            }) && point.workflow_lanes.iter().all(|workflow_lane| {
                HALA_ODE_WORKFLOWS
                    .iter()
                    .any(|workflow| workflow.workflow_id == *workflow_lane)
            }) && point
                .diagnostic_tags
                .iter()
                .all(|diagnostic_tag| HALA_ODE_DIAGNOSTIC_TAGS.contains(diagnostic_tag))
                && HALA_ODE_FOUNDATION_BACKFLOW_TARGETS.contains(&point.writeback_target)
        })
        .collect::<Vec<_>>();

    if HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS.is_empty() {
        return (0.0, Vec::new());
    }

    (
        ready_reuse_points.len() as f64 / HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS.len() as f64,
        ready_reuse_points,
    )
}

pub fn hala_ode_validate_foundation_frozen_cpu_baseline<'a>(
    baseline: &'a HalaOdeFoundationFrozenCpuBaseline,
) -> Result<&'a HalaOdeFoundationFrozenCpuBaseline, String> {
    if baseline.packet != HALA_ODE_CPU_BASELINE_PACKET {
        return Err(format!(
            "baseline.packet must equal the frozen baseline packet {}",
            HALA_ODE_CPU_BASELINE_PACKET
        ));
    }
    if baseline.stage != HalaOdeStage::FoundationFrozen {
        return Err("baseline.stage must stay at foundation_frozen".to_owned());
    }
    if baseline.asset_path != HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET {
        return Err(format!(
            "baseline.asset_path must equal the frozen asset path {}",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET
        ));
    }
    if baseline.reference_profile != HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_REFERENCE_PROFILE {
        return Err(format!(
            "baseline.reference_profile must remain {}",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_REFERENCE_PROFILE
        ));
    }
    if baseline.runtime_alignment != &HALA_ODE_RUNTIME_ALIGNMENT {
        return Err(
            "baseline.runtime_alignment must match the frozen runtime alignment".to_owned(),
        );
    }
    if baseline.baseline_metrics.is_empty() {
        return Err("baseline.baseline_metrics must not be empty".to_owned());
    }

    let mut metric_ids = Vec::with_capacity(baseline.baseline_metrics.len());
    for metric in baseline.baseline_metrics {
        hala_ode_validate_performance_metric(metric)?;
        if metric_ids.contains(&metric.metric_id) {
            return Err("baseline.baseline_metrics must use unique metric_id values".to_owned());
        }
        metric_ids.push(metric.metric_id);
    }

    Ok(baseline)
}

pub fn hala_ode_validate_hardware_promotion_evaluation<'a>(
    evaluation: &'a HalaOdeHardwarePromotionEvaluation,
) -> Result<&'a HalaOdeHardwarePromotionEvaluation, String> {
    let baseline = hala_ode_foundation_frozen_cpu_baseline();
    hala_ode_validate_foundation_frozen_cpu_baseline(&baseline)?;

    if evaluation.packet != HALA_ODE_HARDWARE_EVALUATION_PACKET {
        return Err(format!(
            "evaluation.packet must equal the frozen hardware evaluation packet {}",
            HALA_ODE_HARDWARE_EVALUATION_PACKET
        ));
    }
    if evaluation.stage != HalaOdeStage::FoundationFrozen {
        return Err("evaluation.stage must stay at foundation_frozen".to_owned());
    }
    if evaluation.asset_path != HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET {
        return Err(format!(
            "evaluation.asset_path must equal the frozen asset path {}",
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET
        ));
    }
    ode_require_nonempty_text(evaluation.exit_rule, "evaluation.exit_rule")?;
    if evaluation.runtime_alignment != baseline.runtime_alignment {
        return Err(
            "evaluation.runtime_alignment must match the frozen runtime alignment".to_owned(),
        );
    }
    if evaluation.promotion_candidates.is_empty() {
        return Err("evaluation.promotion_candidates must not be empty".to_owned());
    }

    let baseline_metric_values = baseline
        .baseline_metrics
        .iter()
        .map(|metric| (metric.metric_id, metric.value))
        .collect::<BTreeMap<_, _>>();
    let mut lanes = Vec::with_capacity(evaluation.promotion_candidates.len());
    for candidate in evaluation.promotion_candidates {
        hala_ode_validate_promotion_candidate(candidate, &baseline_metric_values)?;
        if lanes.contains(&candidate.lane) {
            return Err("evaluation.promotion_candidates must use unique lane values".to_owned());
        }
        lanes.push(candidate.lane);
    }

    Ok(evaluation)
}

pub fn hala_ode_validate_foundation_backflow_contract<'a>(
    contract: &'a HalaOdeFoundationBackflowContract,
) -> Result<&'a HalaOdeFoundationBackflowContract, String> {
    let (coverage_ratio, _) = ode_shared_foundation_backflow_coverage();
    if contract.packet != HALA_ODE_BACKFLOW_CONTRACT_PACKET {
        return Err(format!(
            "foundation_backflow_contract.packet must equal the frozen backflow packet {}",
            HALA_ODE_BACKFLOW_CONTRACT_PACKET
        ));
    }
    if contract.topic != HALA_ODE_BACKFLOW_TOPIC {
        return Err(format!(
            "foundation_backflow_contract.topic must equal the frozen topic {}",
            HALA_ODE_BACKFLOW_TOPIC
        ));
    }
    if contract.stage != HalaOdeStage::FoundationFrozen {
        return Err("foundation_backflow_contract.stage must stay at foundation_frozen".to_owned());
    }
    if contract.version_semantics != HALA_ODE_OBJECT_VERSION_TAG {
        return Err(
            "foundation_backflow_contract.version_semantics must equal the frozen ODE version tag"
                .to_owned(),
        );
    }
    if contract.asset_path != HALA_ODE_BACKFLOW_CONTRACT_ASSET {
        return Err(format!(
            "foundation_backflow_contract.asset_path must equal the frozen asset path {}",
            HALA_ODE_BACKFLOW_CONTRACT_ASSET
        ));
    }
    if contract.foundation_freeze_ready != (coverage_ratio == 1.0) {
        return Err(
            "foundation_backflow_contract.foundation_freeze_ready must match the shared foundation backflow closure"
                .to_owned(),
        );
    }
    if contract.writeback_rule != HALA_ODE_BACKFLOW_WRITEBACK_RULE {
        return Err(
            "foundation_backflow_contract.writeback_rule must equal the frozen writeback rule"
                .to_owned(),
        );
    }
    if contract.shared_foundation_reuse_points != &HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS {
        return Err(
            "foundation_backflow_contract.shared_foundation_reuse_points must match the frozen shared foundation reuse points"
                .to_owned(),
        );
    }
    if contract.foundation_backflow_targets != &HALA_ODE_FOUNDATION_BACKFLOW_TARGETS {
        return Err(
            "foundation_backflow_contract.foundation_backflow_targets must match the frozen backflow targets"
                .to_owned(),
        );
    }
    if contract.required_reuse_kinds != ode_expected_required_reuse_kinds().as_slice() {
        return Err(
            "foundation_backflow_contract.required_reuse_kinds must match the shared foundation reuse kinds"
                .to_owned(),
        );
    }
    if contract.workflow_relationships != &HALA_ODE_WORKFLOWS {
        return Err(
            "foundation_backflow_contract.workflow_relationships must match the frozen workflow relationships"
                .to_owned(),
        );
    }
    if contract.integration_targets != &HALA_ODE_INTEGRATION_TARGETS {
        return Err(
            "foundation_backflow_contract.integration_targets must match the frozen integration targets"
                .to_owned(),
        );
    }
    if contract.shared_foundation_alignment != HALA_ODE_SHARED_FOUNDATION_ALIGNMENT {
        return Err(
            "foundation_backflow_contract.shared_foundation_alignment must match the frozen shared foundation alignment"
                .to_owned(),
        );
    }
    if contract.external_bridges != &HALA_ODE_EXTERNAL_BRIDGES {
        return Err(
            "foundation_backflow_contract.external_bridges must match the frozen external bridges"
                .to_owned(),
        );
    }
    if contract.supporting_assets != &HALA_ODE_BACKFLOW_SUPPORTING_ASSETS {
        return Err(
            "foundation_backflow_contract.supporting_assets must match the frozen supporting assets"
                .to_owned(),
        );
    }

    Ok(contract)
}

pub fn hala_ode_validate_builtin_acceptance_report<'a>(
    report: &'a HalaOdeAcceptanceReport,
) -> Result<&'a HalaOdeAcceptanceReport, String> {
    if report.report_id != HALA_ODE_ACCEPTANCE_REPORT_ID {
        return Err("report_id must equal the frozen ODE acceptance report id".to_owned());
    }
    if report.stage != HalaOdeStage::FoundationFrozen {
        return Err("report.stage must stay at foundation_frozen".to_owned());
    }
    if report.workspace_entry != HALA_ODE_WORKSPACE_ENTRY {
        return Err(format!(
            "acceptance_report.workspace_entry must equal the frozen workspace entry {}",
            HALA_ODE_WORKSPACE_ENTRY
        ));
    }
    if report.scheduler_entry != HALA_ODE_SCHEDULER_ENTRY {
        return Err(format!(
            "acceptance_report.scheduler_entry must equal the frozen scheduler entry {}",
            HALA_ODE_SCHEDULER_ENTRY
        ));
    }
    if report.project_entry != HALA_ODE_PROJECT_ENTRY {
        return Err(format!(
            "acceptance_report.project_entry must equal the frozen project entry {}",
            HALA_ODE_PROJECT_ENTRY
        ));
    }
    if report.schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION {
        return Err("schema_version must equal the frozen ODE object schema version".to_owned());
    }
    if report.version_tag != HALA_ODE_OBJECT_VERSION_TAG {
        return Err("version_tag must equal the frozen ODE version tag".to_owned());
    }
    if report.asset_path != HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH {
        return Err(format!(
            "acceptance_report.asset_path must equal the frozen asset path {}",
            HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH
        ));
    }
    if report.gate_results.is_empty() {
        return Err("report.gate_results must not be empty".to_owned());
    }
    if report.gate_results != &HALA_ODE_ACCEPTANCE_GATE_RESULTS {
        return Err(
            "report.gate_results must preserve the frozen acceptance gate ordering".to_owned(),
        );
    }
    if report.overall_passed
        != report
            .gate_results
            .iter()
            .all(|gate_result| gate_result.passed)
    {
        return Err(
            "report.overall_passed must equal the conjunction of gate_results.passed".to_owned(),
        );
    }
    if report.public_sample_ids != ode_expected_public_sample_ids() {
        return Err(
            "report.public_sample_ids must preserve the frozen public sample ordering".to_owned(),
        );
    }
    Ok(report)
}

pub fn hala_ode_acceptance_report() -> HalaOdeAcceptanceReport {
    let foundation_packet = hala_ode_foundation_packet();
    let workspace_entry = hala_ode_workspace_entry();

    let report = HalaOdeAcceptanceReport {
        report_id: HALA_ODE_ACCEPTANCE_REPORT_ID,
        stage: foundation_packet.stage,
        overall_passed: HALA_ODE_ACCEPTANCE_GATE_RESULTS
            .iter()
            .all(|gate_result| gate_result.passed),
        gate_results: &HALA_ODE_ACCEPTANCE_GATE_RESULTS,
        public_sample_ids: HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS
            .iter()
            .map(|asset_path| hala_ode_acceptance_public_sample_id(asset_path))
            .collect(),
        workspace_entry: workspace_entry.workspace_entry,
        scheduler_entry: workspace_entry.scheduler_entry,
        project_entry: workspace_entry.project_entry,
        schema_version: workspace_entry.schema_version,
        version_tag: workspace_entry.version_tag,
        asset_path: HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH,
    };

    hala_ode_validate_builtin_acceptance_report(&report)
        .expect("built-in ODE acceptance report should stay aligned with the frozen contract");
    report
}

pub fn hala_ode_validate_builtin_workspace_bundle<'a>(
    bundle: &'a HalaOdeWorkspaceBundle,
) -> Result<&'a HalaOdeWorkspaceBundle, String> {
    if bundle.bundle_id != HALA_ODE_WORKSPACE_BUNDLE_ID {
        return Err("bundle_id must equal the frozen ODE workspace bundle id".to_owned());
    }
    if bundle.workspace_entry != HALA_ODE_WORKSPACE_ENTRY {
        return Err(format!(
            "workspace_bundle.workspace_entry must equal the frozen workspace entry {}",
            HALA_ODE_WORKSPACE_ENTRY
        ));
    }
    if bundle.scheduler_entry != HALA_ODE_SCHEDULER_ENTRY {
        return Err(format!(
            "workspace_bundle.scheduler_entry must equal the frozen scheduler entry {}",
            HALA_ODE_SCHEDULER_ENTRY
        ));
    }
    if bundle.project_entry != HALA_ODE_PROJECT_ENTRY {
        return Err(format!(
            "workspace_bundle.project_entry must equal the frozen project entry {}",
            HALA_ODE_PROJECT_ENTRY
        ));
    }
    if bundle.schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION {
        return Err("schema_version must equal the frozen ODE object schema version".to_owned());
    }
    if bundle.version_tag != HALA_ODE_OBJECT_VERSION_TAG {
        return Err("version_tag must equal the frozen ODE version tag".to_owned());
    }
    if bundle.asset_path != HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH {
        return Err(format!(
            "workspace_bundle.asset_path must equal the frozen asset path {}",
            HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH
        ));
    }
    if bundle.public_sample_ids != ode_expected_public_sample_ids() {
        return Err(
            "workspace_bundle.public_sample_ids must match acceptance_report.public_sample_ids"
                .to_owned(),
        );
    }

    let workspace_bundle_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
        .map_err(|err| format!("built-in workspace bundle JSON is invalid: {err}"))?;
    let expected_records = workspace_bundle_asset["records"]
        .as_array()
        .ok_or_else(|| "workspace bundle records should be an array".to_owned())?;

    if &bundle.records != expected_records {
        return Err(
            "workspace_bundle.records must preserve the frozen workspace bundle ordering"
                .to_owned(),
        );
    }

    Ok(bundle)
}

pub fn hala_ode_workspace_bundle() -> HalaOdeWorkspaceBundle {
    hala_ode_load_builtin_workspace_bundle()
        .expect("built-in ODE workspace bundle should stay aligned with the frozen contract")
}

pub fn hala_ode_validate_workspace_entry<'a>(
    entry: &'a HalaOdeWorkspaceEntry,
) -> Result<&'a HalaOdeWorkspaceEntry, String> {
    if entry.entry_id != HALA_ODE_WORKSPACE_ENTRY_ID {
        return Err("entry_id must equal the frozen ODE workspace entry id".to_owned());
    }
    if entry.packet != HALA_ODE_WORKSPACE_PACKET {
        return Err(format!(
            "packet must equal the frozen workspace packet id {}",
            HALA_ODE_WORKSPACE_PACKET
        ));
    }
    if entry.schema_version != HALA_ODE_OBJECT_SCHEMA_VERSION {
        return Err("schema_version must equal the frozen ODE object schema version".to_owned());
    }
    if entry.version_tag != HALA_ODE_OBJECT_VERSION_TAG {
        return Err("version_tag must equal the frozen ODE version tag".to_owned());
    }
    if entry.workspace_entry != HALA_ODE_WORKSPACE_ENTRY {
        return Err(format!(
            "workspace_entry.workspace_entry must equal the frozen workspace entry {}",
            HALA_ODE_WORKSPACE_ENTRY
        ));
    }
    if entry.scheduler_entry != HALA_ODE_SCHEDULER_ENTRY {
        return Err(format!(
            "workspace_entry.scheduler_entry must equal the frozen scheduler entry {}",
            HALA_ODE_SCHEDULER_ENTRY
        ));
    }
    if entry.project_entry != HALA_ODE_PROJECT_ENTRY {
        return Err(format!(
            "workspace_entry.project_entry must equal the frozen project entry {}",
            HALA_ODE_PROJECT_ENTRY
        ));
    }
    if entry.asset_path != HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH {
        return Err(format!(
            "workspace_entry.asset_path must equal the frozen asset path {}",
            HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH
        ));
    }
    if entry.foundation_packet.packet != HALA_ODE_FOUNDATION_PACKET {
        return Err(format!(
            "foundation_packet.packet must equal the frozen packet id {}",
            HALA_ODE_FOUNDATION_PACKET
        ));
    }
    if entry.foundation_frozen_cpu_baseline.asset_path
        != HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET
    {
        return Err(format!(
            "foundation_frozen_cpu_baseline.asset_path must equal the frozen asset path {}",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET
        ));
    }
    if entry.hardware_promotion_evaluation.asset_path
        != HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET
    {
        return Err(format!(
            "hardware_promotion_evaluation.asset_path must equal the frozen asset path {}",
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET
        ));
    }
    if entry.foundation_backflow_contract_asset != HALA_ODE_BACKFLOW_CONTRACT_ASSET {
        return Err(format!(
            "foundation_backflow_contract_asset must equal the frozen asset reference {}",
            HALA_ODE_BACKFLOW_CONTRACT_ASSET
        ));
    }
    if entry.foundation_packet_asset != HALA_ODE_FOUNDATION_PACKET_ASSET {
        return Err(format!(
            "foundation_packet_asset must equal the frozen asset reference {}",
            HALA_ODE_FOUNDATION_PACKET_ASSET
        ));
    }
    if entry.acceptance_report_asset != HALA_ODE_ACCEPTANCE_REPORT_ASSET {
        return Err(format!(
            "acceptance_report_asset must equal the frozen asset reference {}",
            HALA_ODE_ACCEPTANCE_REPORT_ASSET
        ));
    }
    if entry.foundation_frozen_cpu_baseline_asset
        != HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET
    {
        return Err(format!(
            "foundation_frozen_cpu_baseline_asset must equal the frozen asset reference {}",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET
        ));
    }
    if entry.hardware_promotion_evaluation_asset
        != HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET
    {
        return Err(format!(
            "hardware_promotion_evaluation_asset must equal the frozen asset reference {}",
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET
        ));
    }
    if entry.foundation_backflow_contract_asset != entry.foundation_packet.backflow_contract_asset {
        return Err(
            "workspace_entry foundation_backflow_contract_asset must match the foundation packet"
                .to_owned(),
        );
    }
    if entry.integration_targets != &HALA_ODE_INTEGRATION_TARGETS {
        return Err(
            "workspace_entry.integration_targets must match the frozen workspace asset".to_owned(),
        );
    }
    if entry.frozen_objects != &HALA_ODE_FROZEN_OBJECTS {
        return Err("workspace_entry frozen_objects must match the foundation packet".to_owned());
    }
    if entry.public_capabilities != &HALA_ODE_PUBLIC_CAPABILITIES {
        return Err(
            "workspace_entry public_capabilities must match the foundation packet".to_owned(),
        );
    }
    if entry.internal_validation_only_capabilities != &HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES {
        return Err(
            "workspace_entry internal_validation_only_capabilities must match the foundation packet"
                .to_owned(),
        );
    }
    if entry.capability_contract_count != entry.foundation_packet.capability_contracts.len() {
        return Err("capability_contract_count must match the frozen foundation packet".to_owned());
    }
    if entry.acceptance_sample_assets != &HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS {
        return Err(
            "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
                .to_owned(),
        );
    }

    let workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
        .map_err(|err| format!("built-in workspace entry JSON is invalid: {err}"))?;

    if workspace_asset["foundation_backflow_contract_asset"].as_str()
        != Some(entry.foundation_backflow_contract_asset)
    {
        return Err(format!(
            "foundation_backflow_contract_asset must equal the frozen asset reference {}",
            HALA_ODE_BACKFLOW_CONTRACT_ASSET
        ));
    }
    if workspace_asset["foundation_packet_asset"].as_str() != Some(entry.foundation_packet_asset) {
        return Err(format!(
            "foundation_packet_asset must equal the frozen asset reference {}",
            HALA_ODE_FOUNDATION_PACKET_ASSET
        ));
    }
    if workspace_asset["acceptance_report_asset"].as_str() != Some(entry.acceptance_report_asset) {
        return Err(format!(
            "acceptance_report_asset must equal the frozen asset reference {}",
            HALA_ODE_ACCEPTANCE_REPORT_ASSET
        ));
    }
    if workspace_asset["foundation_frozen_cpu_baseline_asset"].as_str()
        != Some(entry.foundation_frozen_cpu_baseline_asset)
    {
        return Err(format!(
            "foundation_frozen_cpu_baseline_asset must equal the frozen asset reference {}",
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET
        ));
    }
    if workspace_asset["hardware_promotion_evaluation_asset"].as_str()
        != Some(entry.hardware_promotion_evaluation_asset)
    {
        return Err(format!(
            "hardware_promotion_evaluation_asset must equal the frozen asset reference {}",
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET
        ));
    }
    if ode_json_string_array(&workspace_asset["integration_targets"])
        != ode_slice_to_strings(entry.integration_targets)
    {
        return Err(
            "workspace_entry.integration_targets must match the frozen workspace asset".to_owned(),
        );
    }
    if ode_json_string_array(&workspace_asset["frozen_objects"])
        != ode_slice_to_strings(entry.frozen_objects)
    {
        return Err("workspace_entry frozen_objects must match the foundation packet".to_owned());
    }
    if ode_json_string_array(&workspace_asset["public_capabilities"])
        != ode_slice_to_strings(entry.public_capabilities)
    {
        return Err(
            "workspace_entry public_capabilities must match the foundation packet".to_owned(),
        );
    }
    if ode_json_string_array(&workspace_asset["internal_validation_only_capabilities"])
        != ode_slice_to_strings(entry.internal_validation_only_capabilities)
    {
        return Err(
            "workspace_entry internal_validation_only_capabilities must match the foundation packet"
                .to_owned(),
        );
    }
    if ode_json_string_array(&workspace_asset["acceptance_sample_assets"])
        != ode_slice_to_strings(entry.acceptance_sample_assets)
    {
        return Err(
            "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
                .to_owned(),
        );
    }
    if workspace_asset["capability_contract_count"].as_u64()
        != Some(entry.capability_contract_count as u64)
    {
        return Err("capability_contract_count must match the frozen foundation packet".to_owned());
    }

    Ok(entry)
}

pub fn hala_ode_workspace_entry() -> HalaOdeWorkspaceEntry {
    let entry = HalaOdeWorkspaceEntry {
        entry_id: HALA_ODE_WORKSPACE_ENTRY_ID,
        packet: HALA_ODE_WORKSPACE_PACKET,
        schema_version: HALA_ODE_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_ODE_OBJECT_VERSION_TAG,
        asset_path: HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH,
        workspace_entry: HALA_ODE_WORKSPACE_ENTRY,
        scheduler_entry: HALA_ODE_SCHEDULER_ENTRY,
        project_entry: HALA_ODE_PROJECT_ENTRY,
        integration_targets: &HALA_ODE_INTEGRATION_TARGETS,
        foundation_packet: hala_ode_foundation_packet(),
        foundation_frozen_cpu_baseline: hala_ode_foundation_frozen_cpu_baseline(),
        hardware_promotion_evaluation: hala_ode_hardware_promotion_evaluation(),
        foundation_backflow_contract_asset: HALA_ODE_BACKFLOW_CONTRACT_ASSET,
        foundation_packet_asset: HALA_ODE_FOUNDATION_PACKET_ASSET,
        acceptance_report_asset: HALA_ODE_ACCEPTANCE_REPORT_ASSET,
        acceptance_sample_assets: &HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS,
        foundation_frozen_cpu_baseline_asset: HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET,
        hardware_promotion_evaluation_asset: HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET,
        frozen_objects: &HALA_ODE_FROZEN_OBJECTS,
        public_capabilities: &HALA_ODE_PUBLIC_CAPABILITIES,
        internal_validation_only_capabilities: &HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES,
        capability_contract_count: HALA_ODE_CAPABILITY_CONTRACTS.len(),
    };

    hala_ode_validate_workspace_entry(&entry)
        .expect("built-in ODE workspace entry should stay aligned with the frozen contract");
    entry
}

pub fn hala_ode_capability_contracts() -> &'static [HalaOdeCapabilityContract] {
    &HALA_ODE_CAPABILITY_CONTRACTS
}

pub fn hala_ode_public_capability_contracts() -> Vec<HalaOdeCapabilityContract> {
    HALA_ODE_CAPABILITY_CONTRACTS
        .iter()
        .copied()
        .filter(|contract| contract.commitment == HalaOdeCommitmentLevel::PublicMainline)
        .collect()
}

pub fn hala_ode_internal_validation_capability_contracts() -> Vec<HalaOdeCapabilityContract> {
    HALA_ODE_CAPABILITY_CONTRACTS
        .iter()
        .copied()
        .filter(|contract| contract.commitment == HalaOdeCommitmentLevel::InternalValidation)
        .collect()
}

pub fn hala_ode_workflow_service_bindings() -> &'static [HalaOdeWorkflowServiceBinding] {
    &HALA_ODE_WORKFLOW_SERVICE_BINDINGS
}

pub fn hala_ode_shared_foundation_alignment() -> HalaOdeSharedFoundationAlignment {
    HALA_ODE_SHARED_FOUNDATION_ALIGNMENT
}

pub fn hala_ode_shared_foundation_reuse_points() -> &'static [HalaOdeSharedFoundationReusePoint] {
    &HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS
}

pub fn hala_ode_foundation_backflow_targets() -> &'static [&'static str] {
    &HALA_ODE_FOUNDATION_BACKFLOW_TARGETS
}

pub fn euler<F>(f: F, y0: &[f64], t_span: (f64, f64), dt: f64) -> OdeSolution
where
    F: Fn(f64, &[f64]) -> Vec<f64>,
{
    let mut t = t_span.0;
    let mut y = y0.to_vec();
    let n = y.len();
    let step = dt.abs().max(1.0e-12);
    let mut times = vec![t];
    let mut states = vec![y.clone()];
    let mut nfev = 0;

    while t < t_span.1 - step * 0.5 {
        let dydt = f(t, &y);
        nfev += 1;
        for i in 0..n {
            y[i] += dydt[i] * step;
        }
        t += step;
        times.push(t);
        states.push(y.clone());
    }

    OdeSolution {
        t: times,
        y: states,
        nfev,
        success: true,
    }
}

pub fn rk4<F>(f: F, y0: &[f64], t_span: (f64, f64), dt: f64) -> OdeSolution
where
    F: Fn(f64, &[f64]) -> Vec<f64>,
{
    let mut t = t_span.0;
    let mut y = y0.to_vec();
    let n = y.len();
    let step = dt.abs().max(1.0e-12);
    let mut times = vec![t];
    let mut states = vec![y.clone()];
    let mut nfev = 0;

    while t < t_span.1 - step * 0.5 {
        let k1 = f(t, &y);
        let y2: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * step * k1[i]).collect();
        let k2 = f(t + 0.5 * step, &y2);
        let y3: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * step * k2[i]).collect();
        let k3 = f(t + 0.5 * step, &y3);
        let y4: Vec<f64> = (0..n).map(|i| y[i] + step * k3[i]).collect();
        let k4 = f(t + step, &y4);
        nfev += 4;

        for i in 0..n {
            y[i] += step / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
        }

        t += step;
        times.push(t);
        states.push(y.clone());
    }

    OdeSolution {
        t: times,
        y: states,
        nfev,
        success: true,
    }
}

pub fn dopri5<F>(
    f: F,
    y0: &[f64],
    t_span: (f64, f64),
    rtol: f64,
    atol: f64,
    max_step: f64,
) -> OdeSolution
where
    F: Fn(f64, &[f64]) -> Vec<f64>,
{
    let a2 = 1.0 / 5.0;
    let a3 = 3.0 / 10.0;
    let a4 = 4.0 / 5.0;
    let a5 = 8.0 / 9.0;
    let b21 = 1.0 / 5.0;
    let b31 = 3.0 / 40.0;
    let b32 = 9.0 / 40.0;
    let b41 = 44.0 / 45.0;
    let b42 = -56.0 / 15.0;
    let b43 = 32.0 / 9.0;
    let b51 = 19372.0 / 6561.0;
    let b52 = -25360.0 / 2187.0;
    let b53 = 64448.0 / 6561.0;
    let b54 = -212.0 / 729.0;
    let b61 = 9017.0 / 3168.0;
    let b62 = -355.0 / 33.0;
    let b63 = 46732.0 / 5247.0;
    let b64 = 49.0 / 176.0;
    let b65 = -5103.0 / 18656.0;
    let c1 = 35.0 / 384.0;
    let c3 = 500.0 / 1113.0;
    let c4 = 125.0 / 192.0;
    let c5 = -2187.0 / 6784.0;
    let c6 = 11.0 / 84.0;
    let e1 = 71.0 / 57600.0;
    let e3 = -71.0 / 16695.0;
    let e4 = 71.0 / 1920.0;
    let e5 = -17253.0 / 339200.0;
    let e6 = 22.0 / 525.0;
    let e7 = -1.0 / 40.0;

    let n = y0.len();
    let mut t = t_span.0;
    let mut y = y0.to_vec();
    let mut h = safe_initial_step(t_span, max_step);
    let mut times = vec![t];
    let mut states = vec![y.clone()];
    let mut nfev = 0;

    while t < t_span.1 - 1.0e-12 {
        let h_cap = if max_step.is_finite() && max_step > 0.0 {
            max_step
        } else {
            t_span.1 - t
        };
        h = h.min(t_span.1 - t).min(h_cap);

        let k1 = f(t, &y);
        let y2: Vec<f64> = (0..n).map(|i| y[i] + h * b21 * k1[i]).collect();
        let k2 = f(t + a2 * h, &y2);
        let y3: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b31 * k1[i] + b32 * k2[i]))
            .collect();
        let k3 = f(t + a3 * h, &y3);
        let y4: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b41 * k1[i] + b42 * k2[i] + b43 * k3[i]))
            .collect();
        let k4 = f(t + a4 * h, &y4);
        let y5: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b51 * k1[i] + b52 * k2[i] + b53 * k3[i] + b54 * k4[i]))
            .collect();
        let k5 = f(t + a5 * h, &y5);
        let y6: Vec<f64> = (0..n)
            .map(|i| {
                y[i] + h * (b61 * k1[i] + b62 * k2[i] + b63 * k3[i] + b64 * k4[i] + b65 * k5[i])
            })
            .collect();
        let k6 = f(t + h, &y6);
        nfev += 6;

        let y_new: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (c1 * k1[i] + c3 * k3[i] + c4 * k4[i] + c5 * k5[i] + c6 * k6[i]))
            .collect();
        let k7 = f(t + h, &y_new);
        nfev += 1;

        let mut err = 0.0;
        for i in 0..n {
            let ei =
                h * (e1 * k1[i] + e3 * k3[i] + e4 * k4[i] + e5 * k5[i] + e6 * k6[i] + e7 * k7[i]);
            let sc = atol + rtol * y[i].abs().max(y_new[i].abs());
            err += (ei / sc.max(1.0e-15)).powi(2);
        }
        err = (err / n as f64).sqrt();

        if err <= 1.0 {
            t += h;
            y = y_new;
            times.push(t);
            states.push(y.clone());
        }

        h = (h * adaptive_factor(err)).max(1.0e-12);
    }

    OdeSolution {
        t: times,
        y: states,
        nfev,
        success: true,
    }
}

pub fn implicit_midpoint<F>(f: F, y0: &[f64], t_span: (f64, f64), dt: f64) -> OdeSolution
where
    F: Fn(f64, &[f64]) -> Vec<f64>,
{
    let mut t = t_span.0;
    let mut y = y0.to_vec();
    let n = y.len();
    let step = dt.abs().max(1.0e-12);
    let mut times = vec![t];
    let mut states = vec![y.clone()];
    let mut nfev = 0;

    while t < t_span.1 - step * 0.5 {
        let mut y_mid = y.clone();

        for _ in 0..10 {
            let fm = f(t + 0.5 * step, &y_mid);
            nfev += 1;
            let mut converged = true;

            for i in 0..n {
                let new_val = y[i] + 0.5 * step * fm[i];
                if (new_val - y_mid[i]).abs() > 1.0e-12 {
                    converged = false;
                }
                y_mid[i] = new_val;
            }

            if converged {
                break;
            }
        }

        let fm = f(t + 0.5 * step, &y_mid);
        nfev += 1;
        for i in 0..n {
            y[i] += step * fm[i];
        }
        t += step;
        times.push(t);
        states.push(y.clone());
    }

    OdeSolution {
        t: times,
        y: states,
        nfev,
        success: true,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::Value;
    use std::fs;
    use std::path::PathBuf;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn stage_name(stage: HalaOdeStage) -> &'static str {
        match stage {
            HalaOdeStage::FoundationFrozen => "foundation_frozen",
            HalaOdeStage::FirstUsableCapability => "first_usable_capability",
            HalaOdeStage::CrossModuleCoordination => "cross_module_coordination",
            HalaOdeStage::PerformanceClosure => "performance_closure",
        }
    }

    fn commitment_name(commitment: HalaOdeCommitmentLevel) -> &'static str {
        match commitment {
            HalaOdeCommitmentLevel::PublicMainline => "public_mainline",
            HalaOdeCommitmentLevel::InternalValidation => "internal_validation",
        }
    }

    fn json_string_array(value: &Value) -> Vec<String> {
        value
            .as_array()
            .unwrap()
            .iter()
            .map(|entry| entry.as_str().unwrap().to_owned())
            .collect()
    }

    fn slice_to_strings(values: &[&str]) -> Vec<String> {
        values.iter().map(|value| (*value).to_owned()).collect()
    }

    fn unique_archive_test_dir(label: &str) -> PathBuf {
        let suffix = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        std::env::temp_dir().join(format!("hala_ode_{label}_{suffix}"))
    }

    fn runtime_bundle_archive_fixture() -> HalaOdeRuntimeWorkspaceBundle {
        let system = hala_ode_system_definition("runtime.archive.fixture", "explicit_ode", 1, &[], &[]);
        let initial_values = hala_ode_initial_value_specification(
            "runtime.archive.fixture",
            0.0,
            &["y"],
            &[1.0],
            "runtime_archive_fixture",
            true,
        );
        let solution = OdeSolution {
            t: vec![0.0, 0.25, 0.5],
            y: vec![vec![1.0], vec![0.7788007831], vec![0.6065306597]],
            nfev: 8,
            success: true,
        };
        hala_ode_runtime_workspace_bundle_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "runtime archive fixture",
            &[],
            &[],
        )
    }

    fn workspace_entry_asset_reference_binding_error(
        workspace_asset: &Value,
        field_name: &str,
        expected_archive_asset: &str,
        referenced_asset: &Value,
        referenced_object_name: &str,
        expected_asset_path: &str,
    ) -> Option<String> {
        if workspace_asset[field_name].as_str() != Some(expected_archive_asset) {
            return Some(format!(
                "{field_name} must equal the frozen asset reference {expected_archive_asset}"
            ));
        }
        if referenced_asset["asset_path"].as_str() != Some(expected_asset_path) {
            return Some(format!(
                "{referenced_object_name}.asset_path must equal the frozen asset path {expected_asset_path}"
            ));
        }
        None
    }

    fn workspace_entry_packet_reference_binding_error(
        workspace_asset: &Value,
        field_name: &str,
        expected_archive_asset: &str,
        referenced_packet: &Value,
        referenced_object_name: &str,
        expected_packet_id: &str,
    ) -> Option<String> {
        if workspace_asset[field_name].as_str() != Some(expected_archive_asset) {
            return Some(format!(
                "{field_name} must equal the frozen asset reference {expected_archive_asset}"
            ));
        }
        if referenced_packet["packet"].as_str() != Some(expected_packet_id) {
            return Some(format!(
                "{referenced_object_name}.packet must equal the frozen packet id {expected_packet_id}"
            ));
        }
        None
    }

    fn workspace_entry_frozen_object_binding_error(
        workspace_asset: &Value,
        field_name: &str,
        expected_value: &str,
    ) -> Option<String> {
        if workspace_asset[field_name].as_str() == Some(expected_value) {
            return None;
        }

        let message = match field_name {
            "workspace_entry" => {
                format!(
                    "workspace_entry.workspace_entry must equal the frozen workspace entry {expected_value}"
                )
            }
            "scheduler_entry" => {
                format!(
                    "workspace_entry.scheduler_entry must equal the frozen scheduler entry {expected_value}"
                )
            }
            "project_entry" => {
                format!(
                    "workspace_entry.project_entry must equal the frozen project entry {expected_value}"
                )
            }
            "asset_path" => {
                format!(
                    "workspace_entry.asset_path must equal the frozen asset path {expected_value}"
                )
            }
            _ => panic!("unsupported workspace entry field {field_name}"),
        };
        Some(message)
    }

    fn workspace_entry_string_list_binding_error(
        workspace_asset: &Value,
        field_name: &str,
        expected_values: &[&str],
        mismatch_message: &str,
    ) -> Option<String> {
        if json_string_array(&workspace_asset[field_name]) == slice_to_strings(expected_values) {
            return None;
        }
        Some(mismatch_message.to_owned())
    }

    fn workspace_entry_capability_contract_count_binding_error(
        workspace_asset: &Value,
        expected_count: usize,
    ) -> Option<String> {
        if workspace_asset["capability_contract_count"].as_u64() == Some(expected_count as u64) {
            return None;
        }
        Some("capability_contract_count must match the frozen foundation packet".to_owned())
    }

    fn acceptance_sample_archive_assets() -> Vec<String> {
        [
            hala_ode_ivp_teaching_sample().asset_path,
            hala_ode_bvp_shooting_method_reproduction().asset_path,
            hala_ode_industrial_operating_condition_regression_pack().asset_path,
        ]
        .into_iter()
        .map(|asset_path| format!("{asset_path}.json"))
        .collect()
    }

    fn workspace_entry_acceptance_sample_asset_binding_error(
        workspace_asset: &Value,
        actual_archive_assets: &[&str],
        expected_archive_assets: &[String],
    ) -> Option<String> {
        if json_string_array(&workspace_asset["acceptance_sample_assets"])
            != expected_archive_assets
        {
            return Some(
                "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
                    .to_owned(),
            );
        }
        if slice_to_strings(actual_archive_assets) != expected_archive_assets {
            return Some(
                "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
                    .to_owned(),
            );
        }
        None
    }

    fn workspace_entry_backflow_contract_packet_binding_error(
        workspace_entry_backflow_contract_asset: &str,
        referenced_packet: &Value,
    ) -> Option<String> {
        if referenced_packet["backflow_contract_asset"].as_str()
            != Some(workspace_entry_backflow_contract_asset)
        {
            return Some(
                "workspace_entry foundation_backflow_contract_asset must match the foundation packet"
                    .to_owned(),
            );
        }
        None
    }

    fn assert_json_f64(value: &Value, expected: f64) {
        let observed = value
            .as_f64()
            .expect("JSON value should stay a floating-point number");
        let tolerance = expected.abs().max(1.0) * 1.0e-15;
        assert!(
            (observed - expected).abs() <= tolerance,
            "expected {expected}, observed {observed}, tolerance {tolerance}"
        );
    }

    fn assert_json_f64_array(value: &Value, expected: &[f64]) {
        let observed = value
            .as_array()
            .expect("JSON value should stay an array of floating-point numbers");
        assert_eq!(observed.len(), expected.len());
        for (json_value, expected_value) in observed.iter().zip(expected.iter()) {
            assert_json_f64(json_value, *expected_value);
        }
    }

    fn assert_json_matrix(value: &Value, expected: &[Vec<f64>]) {
        let observed = value
            .as_array()
            .expect("JSON value should stay a matrix of floating-point numbers");
        assert_eq!(observed.len(), expected.len());
        for (json_row, expected_row) in observed.iter().zip(expected.iter()) {
            assert_json_f64_array(json_row, expected_row);
        }
    }

    fn assert_diagnostic_matches_json(
        json_diagnostic: &Value,
        diagnostic: &HalaOdeDiagnosticRecord,
    ) {
        assert_eq!(
            json_diagnostic["code"].as_str(),
            Some(diagnostic.code.as_str())
        );
        assert_eq!(
            json_diagnostic["severity"].as_str(),
            Some(diagnostic.severity.as_str())
        );
        assert_eq!(
            json_diagnostic["message"].as_str(),
            Some(diagnostic.message.as_str())
        );

        let json_context = json_diagnostic["context"]
            .as_object()
            .expect("sample diagnostic context should stay an object");
        assert_eq!(json_context.len(), diagnostic.context.len());
        for (key, expected_value) in diagnostic.context.iter() {
            let json_value = json_context
                .get(key)
                .unwrap_or_else(|| panic!("missing diagnostic context key {key}"));
            match expected_value {
                HalaOdeDiagnosticContextValue::Text(text) => {
                    assert_eq!(json_value.as_str(), Some(text.as_str()));
                }
                HalaOdeDiagnosticContextValue::TextList(values) => {
                    assert_eq!(json_string_array(json_value), values.clone());
                }
                HalaOdeDiagnosticContextValue::Integer(value) => {
                    assert_eq!(json_value.as_i64(), Some(*value));
                }
                HalaOdeDiagnosticContextValue::Float(value) => {
                    assert_json_f64(json_value, *value);
                }
                HalaOdeDiagnosticContextValue::Bool(value) => {
                    assert_eq!(json_value.as_bool(), Some(*value));
                }
            }
        }
    }

    fn assert_system_definition_matches_json(
        json_system: &Value,
        system: &HalaOdeSystemDefinition,
    ) {
        assert_eq!(
            json_system["system_id"].as_str(),
            Some(system.system_id.as_str())
        );
        assert_eq!(
            json_system["system_type"].as_str(),
            Some(system.system_type.as_str())
        );
        assert_eq!(json_system["n_vars"].as_u64(), Some(system.n_vars as u64));
        assert_eq!(
            json_string_array(&json_system["parameter_names"]),
            system.parameter_names
        );
        assert_eq!(
            json_string_array(&json_system["event_rule_names"]),
            system.event_rule_names
        );
        assert_eq!(
            json_string_array(&json_system["integration_targets"]),
            system.integration_targets
        );

        let parameter_bindings = json_system["parameter_bindings"]
            .as_array()
            .expect("parameter_bindings should stay an array");
        assert_eq!(parameter_bindings.len(), system.parameter_bindings.len());
        for (json_binding, binding) in parameter_bindings
            .iter()
            .zip(system.parameter_bindings.iter())
        {
            assert_eq!(
                json_binding["parameter_name"].as_str(),
                Some(binding.parameter_name.as_str())
            );
            assert_json_f64(&json_binding["parameter_value"], binding.parameter_value);
            assert_eq!(
                json_binding["source_tag"].as_str(),
                Some(binding.source_tag.as_str())
            );
            assert_eq!(json_binding["role"].as_str(), Some(binding.role.as_str()));
        }

        let event_rule_contracts = json_system["event_rule_contracts"]
            .as_array()
            .expect("event_rule_contracts should stay an array");
        assert_eq!(
            event_rule_contracts.len(),
            system.event_rule_contracts.len()
        );
        for (json_contract, contract) in event_rule_contracts
            .iter()
            .zip(system.event_rule_contracts.iter())
        {
            assert_eq!(
                json_contract["rule_name"].as_str(),
                Some(contract.rule_name.as_str())
            );
            assert_eq!(
                json_contract["direction"].as_str(),
                Some(contract.direction.as_str())
            );
            assert_eq!(json_contract["terminal"].as_bool(), Some(contract.terminal));
            assert_eq!(json_contract["enabled"].as_bool(), Some(contract.enabled));
            assert_eq!(
                json_contract["source_tag"].as_str(),
                Some(contract.source_tag.as_str())
            );
        }

        assert_eq!(
            json_system["workspace_entry"].as_str(),
            Some(system.workspace_entry.as_str())
        );
        assert_eq!(
            json_system["scheduler_entry"].as_str(),
            Some(system.scheduler_entry.as_str())
        );
        assert_eq!(
            json_system["project_entry"].as_str(),
            Some(system.project_entry.as_str())
        );
        assert_eq!(
            json_system["schema_version"].as_u64(),
            Some(system.schema_version.into())
        );
        assert_eq!(
            json_system["version_tag"].as_str(),
            Some(system.version_tag)
        );
        assert_eq!(json_system["asset_path"].as_str(), Some(system.asset_path));
    }

    fn assert_initial_values_matches_json(
        json_initial_values: &Value,
        initial_values: &HalaOdeInitialValueSpecification,
    ) {
        assert_eq!(
            json_initial_values["system_id"].as_str(),
            Some(initial_values.system_id.as_str())
        );
        assert_json_f64(&json_initial_values["t0"], initial_values.t0);
        assert_eq!(
            json_string_array(&json_initial_values["state_labels"]),
            initial_values.state_labels
        );
        assert_json_f64_array(&json_initial_values["y0"], &initial_values.y0);
        assert_eq!(
            json_initial_values["source_tag"].as_str(),
            Some(initial_values.source_tag.as_str())
        );
        assert_eq!(
            json_initial_values["consistent"].as_bool(),
            Some(initial_values.consistent)
        );
        assert_eq!(
            json_initial_values["workspace_entry"].as_str(),
            Some(initial_values.workspace_entry.as_str())
        );
        assert_eq!(
            json_initial_values["scheduler_entry"].as_str(),
            Some(initial_values.scheduler_entry.as_str())
        );
        assert_eq!(
            json_initial_values["project_entry"].as_str(),
            Some(initial_values.project_entry.as_str())
        );
        assert_eq!(
            json_initial_values["schema_version"].as_u64(),
            Some(initial_values.schema_version.into())
        );
        assert_eq!(
            json_initial_values["version_tag"].as_str(),
            Some(initial_values.version_tag)
        );
        assert_eq!(
            json_initial_values["asset_path"].as_str(),
            Some(initial_values.asset_path)
        );
    }

    fn assert_step_trace_matches_json(
        json_step_trace: &Value,
        step_trace: &HalaOdeStepTraceRecord,
    ) {
        assert_eq!(
            json_step_trace["system_id"].as_str(),
            Some(step_trace.system_id.as_str())
        );
        assert_eq!(
            json_step_trace["solver_name"].as_str(),
            Some(step_trace.solver_name.as_str())
        );
        assert_eq!(
            json_step_trace["accepted_steps"].as_u64(),
            Some(step_trace.accepted_steps as u64)
        );
        assert_eq!(
            json_step_trace["rejected_steps"].as_u64(),
            Some(step_trace.rejected_steps as u64)
        );
        assert_eq!(
            json_step_trace["event_hits"].as_u64(),
            Some(step_trace.event_hits as u64)
        );
        assert_json_f64_array(&json_step_trace["time_grid"], &step_trace.time_grid);
        assert_json_matrix(&json_step_trace["state_preview"], &step_trace.state_preview);

        let json_error_control_profile = &json_step_trace["error_control_profile"];
        if let Some(error_control_profile) = step_trace.error_control_profile.as_ref() {
            assert_eq!(
                json_error_control_profile["solver_name"].as_str(),
                Some(error_control_profile.solver_name.as_str())
            );
            assert_eq!(
                json_error_control_profile["method_family"].as_str(),
                Some(error_control_profile.method_family.as_str())
            );
            assert_eq!(
                json_error_control_profile["step_controller"].as_str(),
                Some(error_control_profile.step_controller.as_str())
            );
            assert_eq!(
                json_error_control_profile["tolerance_mode"].as_str(),
                Some(error_control_profile.tolerance_mode.as_str())
            );
            assert_eq!(
                json_error_control_profile["error_norm_kind"].as_str(),
                Some(error_control_profile.error_norm_kind.as_str())
            );
            assert_json_f64(
                &json_error_control_profile["rtol"],
                error_control_profile.rtol,
            );
            assert_json_f64(
                &json_error_control_profile["atol"],
                error_control_profile.atol,
            );
            assert_eq!(
                json_error_control_profile["max_steps"].as_u64(),
                Some(error_control_profile.max_steps as u64)
            );
            assert_json_f64(
                &json_error_control_profile["initial_step"],
                error_control_profile.initial_step,
            );
            assert_json_f64(
                &json_error_control_profile["min_step"],
                error_control_profile.min_step,
            );
            assert_json_f64(
                &json_error_control_profile["max_step"],
                error_control_profile.max_step,
            );
            assert_eq!(
                json_error_control_profile["adaptive"].as_bool(),
                Some(error_control_profile.adaptive)
            );
            assert_eq!(
                json_error_control_profile["dense_output"].as_bool(),
                Some(error_control_profile.dense_output)
            );
        } else {
            assert!(json_error_control_profile.is_null());
        }

        assert_eq!(
            json_step_trace["workspace_entry"].as_str(),
            Some(step_trace.workspace_entry.as_str())
        );
        assert_eq!(
            json_step_trace["scheduler_entry"].as_str(),
            Some(step_trace.scheduler_entry.as_str())
        );
        assert_eq!(
            json_step_trace["project_entry"].as_str(),
            Some(step_trace.project_entry.as_str())
        );
        assert_eq!(
            json_step_trace["schema_version"].as_u64(),
            Some(step_trace.schema_version.into())
        );
        assert_eq!(
            json_step_trace["version_tag"].as_str(),
            Some(step_trace.version_tag)
        );
        assert_eq!(
            json_step_trace["asset_path"].as_str(),
            Some(step_trace.asset_path)
        );
    }

    fn assert_result_archive_matches_json(
        json_result_archive: &Value,
        result_archive: &HalaOdeResultArchive,
    ) {
        assert_system_definition_matches_json(
            &json_result_archive["system_definition"],
            &result_archive.system_definition,
        );
        assert_initial_values_matches_json(
            &json_result_archive["initial_values"],
            &result_archive.initial_values,
        );
        assert_step_trace_matches_json(
            &json_result_archive["step_trace"],
            &result_archive.step_trace,
        );
        assert_eq!(
            json_result_archive["status"].as_str(),
            Some(result_archive.status.as_str())
        );
        assert_eq!(
            json_result_archive["message"].as_str(),
            Some(result_archive.message.as_str())
        );
        assert_eq!(
            json_string_array(&json_result_archive["workspace_targets"]),
            result_archive.workspace_targets
        );

        let diagnostics = json_result_archive["diagnostics"]
            .as_array()
            .expect("result_archive diagnostics should stay an array");
        assert_eq!(diagnostics.len(), result_archive.diagnostics.len());
        for (json_diagnostic, diagnostic) in
            diagnostics.iter().zip(result_archive.diagnostics.iter())
        {
            assert_diagnostic_matches_json(json_diagnostic, diagnostic);
        }

        assert_eq!(
            json_result_archive["workspace_entry"].as_str(),
            Some(result_archive.workspace_entry.as_str())
        );
        assert_eq!(
            json_result_archive["scheduler_entry"].as_str(),
            Some(result_archive.scheduler_entry.as_str())
        );
        assert_eq!(
            json_result_archive["project_entry"].as_str(),
            Some(result_archive.project_entry.as_str())
        );
        assert_eq!(
            json_result_archive["schema_version"].as_u64(),
            Some(result_archive.schema_version.into())
        );
        assert_eq!(
            json_result_archive["version_tag"].as_str(),
            Some(result_archive.version_tag)
        );
        assert_eq!(
            json_result_archive["asset_path"].as_str(),
            Some(result_archive.asset_path)
        );
    }

    #[test]
    fn test_euler_exponential_decay() {
        let sol = euler(|_t, y| vec![-y[0]], &[1.0], (0.0, 1.0), 0.001);
        let last = sol.y.last().unwrap()[0];
        assert!((last - (-1.0f64).exp()).abs() < 0.01);
    }

    #[test]
    fn test_rk4_exponential_decay() {
        let sol = rk4(|_t, y| vec![-y[0]], &[1.0], (0.0, 1.0), 0.01);
        let last = sol.y.last().unwrap()[0];
        assert!((last - (-1.0f64).exp()).abs() < 1.0e-6);
    }

    #[test]
    fn test_foundation_packet_covers_frozen_contract() {
        let packet = hala_ode_foundation_packet();
        assert_eq!(packet.packet, HALA_ODE_FOUNDATION_PACKET);
        assert_eq!(packet.stage, HalaOdeStage::FoundationFrozen);
        assert_eq!(packet.version_semantics, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(packet.frozen_objects.len(), HALA_ODE_FROZEN_OBJECTS.len());
        assert_eq!(packet.formal_objects.len(), 4);
        assert_eq!(packet.formal_asset_packs.len(), 3);
        assert_eq!(packet.workflows.len(), 5);
        assert_eq!(packet.capability_contracts.len(), 22);
        assert_eq!(packet.workflow_service_bindings.len(), 5);
        assert_eq!(packet.shared_foundation_reuse_points.len(), 4);
        assert_eq!(packet.foundation_backflow_targets.len(), 4);
        assert_eq!(
            packet.backflow_contract_asset,
            HALA_ODE_BACKFLOW_CONTRACT_ASSET
        );
        assert_eq!(packet.acceptance_gates.len(), 5);
        assert_eq!(packet.stage_deliverables.len(), 10);
        assert_eq!(packet.external_bridges.len(), 3);
        assert_eq!(packet.diagnostic_tags.len(), HALA_ODE_DIAGNOSTIC_TAGS.len());
        assert!(packet
            .public_capabilities
            .contains(&"formal_result_archive"));
        assert!(packet
            .public_capabilities
            .contains(&"workflow_system_modeling_and_initial_value_confirmation"));
        assert!(packet
            .public_capabilities
            .contains(&"workflow_teaching_example_delivery"));
        assert!(packet
            .public_capabilities
            .contains(&"workflow_shooting_method_reproduction"));
        assert_eq!(
            packet.shared_foundation_alignment.runtime_error_model,
            "runtime.error_model"
        );
        assert!(packet
            .acceptance_gates
            .iter()
            .any(|gate| gate.gate_id == "shared_foundation_backflow_closure"));
        assert!(
            packet
                .stage_deliverables
                .iter()
                .any(|deliverable| deliverable.deliverable_id
                    == "shared_foundation_backflow_contract")
        );
    }

    #[test]
    fn test_shared_foundation_backflow_targets_cover_all_reuse_points() {
        let targets = hala_ode_foundation_backflow_targets();
        let reuse_points = hala_ode_shared_foundation_reuse_points();

        assert_eq!(targets.len(), 4);
        assert_eq!(reuse_points.len(), 4);
        assert!(reuse_points
            .iter()
            .all(|reuse_point| targets.contains(&reuse_point.writeback_target)));
        assert!(reuse_points
            .iter()
            .any(|reuse_point| reuse_point.reuse_kind == "formal_object"));
        assert!(reuse_points
            .iter()
            .any(|reuse_point| reuse_point.reuse_kind == "diagnostic_contract"));
    }

    #[test]
    fn test_capability_contracts_match_foundation_packet_asset() {
        let foundation_packet_asset = hala_ode_asset("foundation_packet").unwrap();

        for contract in HALA_ODE_CAPABILITY_CONTRACTS.iter() {
            assert!(
                foundation_packet_asset.contains(&format!(
                    "\"capability_id\": \"{}\"",
                    contract.capability_id
                )),
                "foundation packet asset is missing capability contract {}",
                contract.capability_id
            );
            assert!(
                foundation_packet_asset.contains(&format!(
                    "\"promotion_rule\": \"{}\"",
                    contract.promotion_rule
                )),
                "foundation packet asset is missing promotion rule for capability {}",
                contract.capability_id
            );
        }
    }

    #[test]
    fn test_result_archive_builder_keeps_formal_objects() {
        let solution = rk4(|_t, y| vec![-y[0]], &[1.0], (0.0, 1.0), 0.1);
        let system = hala_ode_system_definition(
            "decay",
            "explicit",
            1,
            &["lambda"],
            &["terminal_threshold"],
        );
        let initial_values = hala_ode_initial_value_specification(
            "decay",
            0.0,
            &["y"],
            &[1.0],
            "teaching_sample",
            true,
        );
        let archive = hala_ode_result_archive_from_solution(
            system,
            initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "integration completed",
        );

        assert_eq!(archive.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(archive.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(archive.system_definition.system_id, "decay");
        assert_eq!(
            archive.initial_values.asset_path,
            "time_advance_event_cache_pack/initial_value_specification"
        );
        assert_eq!(archive.step_trace.accepted_steps, solution.t.len() - 1);
        assert_eq!(
            archive.workspace_targets.len(),
            HALA_ODE_INTEGRATION_TARGETS.len()
        );
        assert!(archive.system_definition.parameter_bindings.is_empty());
        assert!(archive.system_definition.event_rule_contracts.is_empty());
        let error_control_profile = archive
            .step_trace
            .error_control_profile
            .as_ref()
            .expect("runtime step trace should emit a frozen error_control_profile");
        assert_eq!(error_control_profile.solver_name, "rk4");
        assert_eq!(error_control_profile.method_family, "explicit_runge_kutta");
        assert_eq!(error_control_profile.step_controller, "fixed_step");
        assert_eq!(error_control_profile.tolerance_mode, "scalar");
        assert_eq!(error_control_profile.error_norm_kind, "weighted_rms");
        assert_eq!(error_control_profile.rtol, 1.0e-6);
        assert_eq!(error_control_profile.atol, 1.0e-9);
        assert_eq!(error_control_profile.max_steps, 80);
        assert!((error_control_profile.initial_step - 0.1).abs() < 1.0e-12);
        assert_eq!(error_control_profile.min_step, 0.0);
        assert!((error_control_profile.max_step - 1.0).abs() < 1.0e-12);
        assert!(!error_control_profile.adaptive);
        assert!(!error_control_profile.dense_output);
        assert!(archive.diagnostics.is_empty());
        assert_eq!(archive.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(archive.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(archive.project_entry, HALA_ODE_PROJECT_ENTRY);
    }

    #[test]
    fn test_event_audit_report_builds_formal_event_cache_records() {
        let sample = hala_ode_industrial_operating_condition_regression_pack();
        let event = hala_ode_event_object(
            &sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            &[0.69, 344.0, 0.81],
            "positive",
            true,
            "industrial_regression_pack",
        );

        let report = hala_ode_build_event_audit_report(
            &sample.system_definition,
            &sample.step_trace,
            &[event.clone()],
            &[],
        );

        assert_eq!(report.system_id, sample.system_definition.system_id);
        assert_eq!(report.solver_name, sample.step_trace.solver_name);
        assert_eq!(report.event_count, 1);
        assert_eq!(report.terminal_event_count, 1);
        assert_eq!(report.event_objects, vec![event.clone()]);
        assert_eq!(report.root_location_records.len(), 1);
        assert_eq!(report.jump_state_packs.len(), 1);
        assert_eq!(report.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(report.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(report.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(report.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(report.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(
            report.asset_path,
            "time_advance_event_cache_pack/event_audit_report"
        );

        let root_location = &report.root_location_records[0];
        assert_eq!(root_location.rule_name, "temperature_trip");
        assert_eq!(root_location.event_index, 0);
        assert_eq!(root_location.bracket_start_time, 2.0);
        assert_eq!(root_location.bracket_end_time, 2.7);
        assert_eq!(root_location.located_time, 2.7);
        assert_eq!(root_location.location_method, "sample_hit");
        assert_eq!(root_location.direction, "rising");
        assert!(root_location.terminal);
        assert_eq!(
            root_location.asset_path,
            "time_advance_event_cache_pack/root_location_record"
        );

        let jump_state = &report.jump_state_packs[0];
        assert_eq!(jump_state.rule_name, "temperature_trip");
        assert_eq!(jump_state.event_index, 0);
        assert_eq!(jump_state.t_event, 2.7);
        assert_eq!(jump_state.pre_event_time, 2.0);
        assert_eq!(jump_state.post_event_time, 2.7);
        assert_eq!(jump_state.pre_event_state, vec![0.71, 340.6, 0.67]);
        assert_eq!(jump_state.event_state, vec![0.69, 344.0, 0.81]);
        assert_eq!(jump_state.post_event_state, vec![0.69, 344.0, 0.81]);
        assert!(!jump_state.jump_applied);
        assert!(jump_state.terminal);
        assert_eq!(
            jump_state.asset_path,
            "time_advance_event_cache_pack/jump_state_pack"
        );

        assert_eq!(report.diagnostics.len(), 3);
        assert_eq!(report.diagnostics[0].code, "HALA_ODE_EVENT_OBJECTS_READY");
        assert_eq!(
            report.diagnostics[1].code,
            "HALA_ODE_ROOT_LOCATION_RECORDS_READY"
        );
        assert_eq!(
            report.diagnostics[2].code,
            "HALA_ODE_JUMP_STATE_PACKS_READY"
        );
        assert_eq!(
            report.diagnostics[0].context.get("event_count"),
            Some(&HalaOdeDiagnosticContextValue::Integer(1))
        );
        assert_eq!(
            report.diagnostics[0].context.get("terminal_event_count"),
            Some(&HalaOdeDiagnosticContextValue::Integer(1))
        );
        assert_eq!(
            report.diagnostics[2].context.get("jump_applied"),
            Some(&HalaOdeDiagnosticContextValue::Bool(false))
        );
    }

    #[test]
    fn test_event_audit_report_interpolates_explicit_bracket_metadata() {
        let system = hala_ode_system_definition(
            "teaching.event_bracket_interpolation",
            "explicit_ode",
            1,
            &[],
            &["crossing"],
        );
        let step_trace = hala_ode_step_trace_record(
            &system.system_id,
            "dopri5",
            &OdeSolution {
                t: vec![0.0, 1.0, 2.0],
                y: vec![vec![0.0], vec![1.0], vec![2.0]],
                nfev: 6,
                success: true,
            },
            0,
            1,
        );
        let event = hala_ode_event_object_with_bracket(
            &system.system_id,
            "crossing",
            0,
            0.75,
            &[0.75],
            "rising",
            true,
            "unit_test",
            Some(0.5),
            Some(1.5),
            Some("brent_root"),
        );

        let report = hala_ode_build_event_audit_report(&system, &step_trace, &[event.clone()], &[]);

        assert_eq!(report.event_objects, vec![event]);
        assert_eq!(report.root_location_records[0].bracket_start_time, 0.5);
        assert_eq!(report.root_location_records[0].bracket_end_time, 1.5);
        assert_eq!(report.root_location_records[0].location_method, "brent_root");
        assert_eq!(report.jump_state_packs[0].pre_event_time, 0.5);
        assert_eq!(report.jump_state_packs[0].post_event_time, 1.5);
        assert_eq!(report.jump_state_packs[0].pre_event_state, vec![0.5]);
        assert_eq!(report.jump_state_packs[0].event_state, vec![0.75]);
        assert_eq!(report.jump_state_packs[0].post_event_state, vec![1.5]);

        let report_json = event_audit_report_to_json(&report);
        assert!(
            report_json["event_objects"][0]
                .get("bracket_start_time")
                .is_none()
        );
        assert!(
            report_json["event_objects"][0]
                .get("location_method")
                .is_none()
        );
    }

    #[test]
    fn test_event_audit_report_emits_empty_diagnostic_when_no_events_exist() {
        let sample = hala_ode_ivp_teaching_sample();
        let report = hala_ode_build_event_audit_report(
            &sample.system_definition,
            &sample.step_trace,
            &[],
            &[],
        );

        assert_eq!(report.system_id, sample.system_definition.system_id);
        assert_eq!(report.solver_name, sample.step_trace.solver_name);
        assert_eq!(report.event_count, 0);
        assert_eq!(report.terminal_event_count, 0);
        assert!(report.event_objects.is_empty());
        assert!(report.root_location_records.is_empty());
        assert!(report.jump_state_packs.is_empty());
        assert_eq!(report.diagnostics.len(), 1);
        assert_eq!(report.diagnostics[0].code, "HALA_ODE_EVENT_AUDIT_EMPTY");
        assert_eq!(
            report.diagnostics[0].context.get("solver_name"),
            Some(&HalaOdeDiagnosticContextValue::Text(
                sample.step_trace.solver_name.clone()
            ))
        );
        assert_eq!(
            report.diagnostics[0].context.get("event_hits"),
            Some(&HalaOdeDiagnosticContextValue::Integer(0))
        );
    }

    #[test]
    fn test_runtime_pack_builders_from_solution_preserve_formal_boundary() {
        let solution = rk4(|_t, y| vec![-y[0]], &[1.0], (0.0, 1.0), 0.25);
        let system =
            hala_ode_system_definition("teaching.scalar_decay", "explicit_ode", 1, &["decay"], &[]);
        let initial_values = hala_ode_initial_value_specification(
            "teaching.scalar_decay",
            0.0,
            &["y"],
            &[1.0],
            "unit_test",
            true,
        );

        let dynamics_pack = hala_ode_dynamics_result_object_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "integration completed",
        );
        let time_pack = hala_ode_time_advance_event_cache_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            &[],
            &[],
        );
        let records = hala_ode_workspace_records(
            &dynamics_pack.system_definition,
            &time_pack.initial_values,
            &time_pack.step_trace,
            &time_pack.event_audit_report,
            &dynamics_pack.result_archive,
        );

        assert_eq!(
            dynamics_pack.pack_id,
            HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ID
        );
        assert_eq!(
            dynamics_pack.asset_path,
            HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH
        );
        assert_eq!(
            dynamics_pack.contained_assets,
            slice_to_strings(&HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_CONTENTS)
        );
        assert_eq!(
            dynamics_pack.integration_targets,
            system.integration_targets
        );
        assert_eq!(dynamics_pack.result_archive.system_definition, system);
        assert_eq!(dynamics_pack.result_archive.initial_values, initial_values);

        assert_eq!(time_pack.pack_id, HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ID);
        assert_eq!(
            time_pack.asset_path,
            HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH
        );
        assert_eq!(
            time_pack.contained_assets,
            slice_to_strings(&HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS)
        );
        assert_eq!(time_pack.integration_targets, system.integration_targets);
        assert_eq!(time_pack.event_audit_report.event_count, 0);
        assert_eq!(
            time_pack
                .step_trace
                .error_control_profile
                .as_ref()
                .map(|profile| profile.solver_name.as_str()),
            Some("rk4")
        );

        let dynamics_pack_json = dynamics_result_object_pack_to_json(&dynamics_pack);
        assert_system_definition_matches_json(
            &dynamics_pack_json["system_definition"],
            &dynamics_pack.system_definition,
        );
        assert_result_archive_matches_json(
            &dynamics_pack_json["result_archive"],
            &dynamics_pack.result_archive,
        );
        assert_eq!(
            json_string_array(&dynamics_pack_json["integration_targets"]),
            dynamics_pack.integration_targets
        );
        assert_eq!(
            json_string_array(&dynamics_pack_json["contained_assets"]),
            dynamics_pack.contained_assets
        );

        let time_pack_json = time_advance_event_cache_pack_to_json(&time_pack);
        assert_initial_values_matches_json(
            &time_pack_json["initial_values"],
            &time_pack.initial_values,
        );
        assert_step_trace_matches_json(&time_pack_json["step_trace"], &time_pack.step_trace);
        assert_eq!(
            time_pack_json["event_audit_report"]["event_count"].as_u64(),
            Some(0)
        );
        assert_eq!(
            json_string_array(&time_pack_json["integration_targets"]),
            time_pack.integration_targets
        );
        assert_eq!(
            json_string_array(&time_pack_json["contained_assets"]),
            time_pack.contained_assets
        );

        assert_eq!(records.len(), 7);
        assert_eq!(
            records
                .iter()
                .map(|record| {
                    record["asset_path"]
                        .as_str()
                        .expect("workspace record should expose asset_path")
                        .to_owned()
                })
                .collect::<Vec<_>>(),
            vec![
                HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH.to_owned(),
                HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH.to_owned(),
                "dynamics_result_object_pack/system_definition_object".to_owned(),
                "time_advance_event_cache_pack/initial_value_specification".to_owned(),
                "time_advance_event_cache_pack/step_trace_record".to_owned(),
                "time_advance_event_cache_pack/event_audit_report".to_owned(),
                "dynamics_result_object_pack/result_archive".to_owned(),
            ]
        );
        assert_eq!(records[0], dynamics_pack_json);
        assert_eq!(records[1], time_pack_json);
        assert_system_definition_matches_json(&records[2], &dynamics_pack.system_definition);
        assert_initial_values_matches_json(&records[3], &time_pack.initial_values);
        assert_step_trace_matches_json(&records[4], &time_pack.step_trace);
        assert_eq!(
            records[4]["error_control_profile"]["solver_name"].as_str(),
            Some("rk4")
        );
        assert_eq!(records[5]["event_count"].as_u64(), Some(0));
        assert_result_archive_matches_json(&records[6], &dynamics_pack.result_archive);
    }

    #[test]
    fn test_runtime_pack_workspace_records_keep_event_audit_payload_without_repacking() {
        let sample = hala_ode_industrial_operating_condition_regression_pack();
        let event = hala_ode_event_object(
            &sample.system_definition.system_id,
            "temperature_trip",
            0,
            2.7,
            &[0.69, 344.0, 0.81],
            "positive",
            true,
            "industrial_regression_pack",
        );
        let event_audit_report = hala_ode_build_event_audit_report(
            &sample.system_definition,
            &sample.step_trace,
            &[event.clone()],
            &[],
        );

        let records = hala_ode_workspace_records(
            &sample.system_definition,
            &sample.initial_values,
            &sample.step_trace,
            &event_audit_report,
            &sample.result_archive,
        );

        assert_eq!(
            records[0]["result_archive"]["status"].as_str(),
            Some("event_terminal")
        );
        assert_eq!(
            records[1]["event_audit_report"]["event_count"].as_u64(),
            Some(1)
        );
        assert_eq!(
            records[1]["event_audit_report"]["event_objects"][0]["rule_name"].as_str(),
            Some(event.rule_name.as_str())
        );
        assert_eq!(
            records[1]["event_audit_report"]["root_location_records"][0]["location_method"]
                .as_str(),
            Some("sample_hit")
        );
        assert_eq!(
            records[1]["event_audit_report"]["jump_state_packs"][0]["t_event"].as_f64(),
            Some(2.7)
        );
        assert_eq!(
            records[5]["event_objects"][0]["source_tag"].as_str(),
            Some(event.source_tag.as_str())
        );
        assert_eq!(
            records[6]["status"].as_str(),
            Some(sample.result_archive.status.as_str())
        );
        assert_eq!(
            json_string_array(&records[0]["integration_targets"]),
            sample.system_definition.integration_targets
        );
        assert_eq!(
            json_string_array(&records[1]["contained_assets"]),
            slice_to_strings(&HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_CONTENTS)
        );
    }

    #[test]
    fn test_runtime_workspace_bundle_matches_pack_exports_and_record_order() {
        let system = hala_ode_system_definition("runtime.bundle.test", "explicit_ode", 1, &[], &[]);
        let initial_values = hala_ode_initial_value_specification(
            "runtime.bundle.test",
            0.0,
            &["y"],
            &[1.0],
            "runtime_bundle_test",
            true,
        );
        let solution = OdeSolution {
            t: vec![0.0, 0.5, 1.0],
            y: vec![vec![1.0], vec![0.607], vec![0.368]],
            nfev: 12,
            success: true,
        };
        let dynamics_pack = hala_ode_dynamics_result_object_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "runtime bundle export",
        );
        let time_pack = hala_ode_time_advance_event_cache_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            &[],
            &[],
        );
        let bundle = hala_ode_runtime_workspace_bundle(&dynamics_pack, &time_pack);
        let bundle_from_solution = hala_ode_runtime_workspace_bundle_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "runtime bundle export",
            &[],
            &[],
        );
        let expected_records = hala_ode_workspace_records(
            &dynamics_pack.system_definition,
            &time_pack.initial_values,
            &time_pack.step_trace,
            &time_pack.event_audit_report,
            &dynamics_pack.result_archive,
        );

        assert_eq!(bundle.bundle_id, HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID);
        assert_eq!(
            bundle.asset_path,
            HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH
        );
        assert_eq!(bundle.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(bundle.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(bundle.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(bundle.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(bundle.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(bundle.dynamics_result_object_pack, dynamics_pack);
        assert_eq!(bundle.time_advance_event_cache_pack, time_pack);
        assert_eq!(bundle.workspace_records(), expected_records);
        assert_eq!(bundle_from_solution.workspace_records(), expected_records);

        let bundle_json = runtime_workspace_bundle_to_json(&bundle);
        assert_eq!(
            bundle_json["bundle_id"].as_str(),
            Some(HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ID)
        );
        assert_eq!(
            bundle_json["asset_path"].as_str(),
            Some(HALA_ODE_RUNTIME_WORKSPACE_BUNDLE_ASSET_PATH)
        );
        assert_eq!(
            bundle_json["workspace_entry"].as_str(),
            Some(HALA_ODE_WORKSPACE_ENTRY)
        );
        assert_eq!(
            bundle_json["workspace_records"].as_array(),
            Some(&expected_records)
        );
        assert_eq!(
            bundle_json["dynamics_result_object_pack"]["asset_path"].as_str(),
            Some(HALA_ODE_DYNAMICS_RESULT_OBJECT_PACK_ASSET_PATH)
        );
        assert_eq!(
            bundle_json["time_advance_event_cache_pack"]["asset_path"].as_str(),
            Some(HALA_ODE_TIME_ADVANCE_EVENT_CACHE_PACK_ASSET_PATH)
        );
    }

    #[test]
    fn test_runtime_workspace_bundle_validator_rejects_step_trace_drift() {
        let system =
            hala_ode_system_definition("runtime.bundle.drift", "explicit_ode", 1, &[], &[]);
        let initial_values = hala_ode_initial_value_specification(
            "runtime.bundle.drift",
            0.0,
            &["y"],
            &[1.0],
            "runtime_bundle_drift",
            true,
        );
        let solution = OdeSolution {
            t: vec![0.0, 0.5, 1.0],
            y: vec![vec![1.0], vec![0.607], vec![0.368]],
            nfev: 12,
            success: true,
        };
        let dynamics_pack = hala_ode_dynamics_result_object_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            "success",
            "runtime bundle drift",
        );
        let time_pack = hala_ode_time_advance_event_cache_pack_from_solution(
            &system,
            &initial_values,
            "rk4",
            &solution,
            0,
            0,
            &[],
            &[],
        );
        let mut bundle = hala_ode_runtime_workspace_bundle(&dynamics_pack, &time_pack);
        bundle
            .dynamics_result_object_pack
            .result_archive
            .step_trace
            .accepted_steps += 1;

        assert_eq!(
            hala_ode_validate_runtime_workspace_bundle(&bundle).unwrap_err(),
            "runtime_workspace_bundle.step_trace must match dynamics_result_object_pack.result_archive.step_trace"
        );
    }

    #[test]
    fn test_archived_workspace_package_round_trips_runtime_bundle() {
        let bundle = runtime_bundle_archive_fixture();
        let archive_root = unique_archive_test_dir("roundtrip");

        let archived = hala_ode_archive_workspace_package(&archive_root, &bundle).unwrap();
        let validation = hala_ode_validate_archived_workspace_package(&archive_root);
        let loaded_bundle = hala_ode_load_archived_runtime_workspace_bundle(&archive_root).unwrap();
        let loaded_formal_result = hala_ode_load_archived_formal_result(&archive_root).unwrap();

        assert_eq!(archived.foundation_assets.len(), hala_ode_asset_names().len());
        assert_eq!(archived.workspace_records.len(), bundle.workspace_records().len());
        assert!(archived.runtime_workspace_bundle.exists());
        assert!(validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|item| item.code == "HALA_ODE_ARCHIVE_VALIDATED"));
        assert_eq!(loaded_bundle, bundle);
        assert_eq!(loaded_formal_result.archive_root, archive_root);
        assert_eq!(loaded_formal_result.workspace_bundle, bundle);
        assert!(loaded_formal_result
            .validation_report
            .as_ref()
            .is_some_and(|report| report.valid));

        fs::remove_dir_all(&archive_root).unwrap();
    }

    #[test]
    fn test_archived_workspace_package_reports_runtime_record_content_drift() {
        let bundle = runtime_bundle_archive_fixture();
        let archive_root = unique_archive_test_dir("record_drift");
        let archived = hala_ode_archive_workspace_package(&archive_root, &bundle).unwrap();
        let step_trace_path = archived
            .workspace_records
            .get("time_advance_event_cache_pack/step_trace_record.json")
            .unwrap();
        let mut step_trace_payload: Value =
            serde_json::from_str(&fs::read_to_string(step_trace_path).unwrap()).unwrap();
        step_trace_payload["accepted_steps"] =
            Value::from(step_trace_payload["accepted_steps"].as_u64().unwrap() + 1);
        fs::write(
            step_trace_path,
            serde_json::to_string_pretty(&step_trace_payload).unwrap(),
        )
        .unwrap();

        let validation = hala_ode_validate_archived_workspace_package(&archive_root);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|item| item.code == "HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH"));
        assert!(hala_ode_load_archived_formal_result(&archive_root)
            .unwrap_err()
            .contains("HALA_ODE_ARCHIVE_RUNTIME_RECORD_CONTENT_MISMATCH"));

        fs::remove_dir_all(&archive_root).unwrap();
    }

    #[test]
    fn test_ivp_teaching_sample_exposes_typed_frozen_wrapper() {
        let sample = hala_ode_ivp_teaching_sample();

        assert_eq!(sample.pack_id, "ode_ivp_teaching_sample_pack");
        assert_eq!(sample.sample_id, "ivp_teaching_sample");
        assert_eq!(sample.scenario, "ODE IVP teaching example");
        assert_eq!(sample.workflow_id, "teaching_example_delivery");
        assert_eq!(
            sample.reference_profile,
            "matlab_ode_suite_workflow_reference"
        );
        assert!(sample.public);
        assert_eq!(
            sample.required_gate_ids,
            vec![
                "functional_object_coverage".to_owned(),
                "workflow_coverage".to_owned(),
                "teaching_and_reproduction_error".to_owned(),
            ]
        );
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(&HALA_ODE_DIAGNOSTIC_TAGS)
        );
        assert_eq!(
            sample.system_definition.parameter_bindings.len(),
            sample.system_definition.parameter_names.len()
        );
        assert_eq!(sample.system_definition.event_rule_contracts.len(), 1);
        assert_eq!(
            sample
                .step_trace
                .error_control_profile
                .as_ref()
                .map(|profile| profile.solver_name.as_str()),
            Some("dopri5")
        );
        assert_eq!(
            sample.result_archive.system_definition,
            sample.system_definition
        );
        assert_eq!(sample.result_archive.initial_values, sample.initial_values);
        assert_eq!(sample.result_archive.step_trace, sample.step_trace);
        assert_eq!(sample.result_archive.diagnostics, sample.diagnostics);
        assert_eq!(sample.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(sample.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(sample.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(sample.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(sample.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(sample.asset_path, "teaching_samples/ivp_teaching_sample");
    }

    #[test]
    fn test_ivp_teaching_sample_matches_json_asset() {
        let sample = hala_ode_ivp_teaching_sample();
        let asset: Value = serde_json::from_str(HALA_ODE_IVP_TEACHING_SAMPLE_JSON)
            .expect("ivp teaching sample JSON should stay valid");

        assert_eq!(asset["pack_id"].as_str(), Some(sample.pack_id.as_str()));
        assert_eq!(asset["sample_id"].as_str(), Some(sample.sample_id.as_str()));
        assert_eq!(asset["scenario"].as_str(), Some(sample.scenario.as_str()));
        assert_eq!(
            asset["workflow_id"].as_str(),
            Some(sample.workflow_id.as_str())
        );
        assert_eq!(
            asset["reference_profile"].as_str(),
            Some(sample.reference_profile.as_str())
        );
        assert_eq!(asset["public"].as_bool(), Some(sample.public));
        assert_eq!(
            json_string_array(&asset["required_gate_ids"]),
            sample.required_gate_ids
        );
        assert_eq!(
            json_string_array(&asset["expected_diagnostic_tags"]),
            sample.expected_diagnostic_tags
        );

        assert_system_definition_matches_json(
            &asset["system_definition"],
            &sample.system_definition,
        );
        assert_initial_values_matches_json(&asset["initial_values"], &sample.initial_values);
        assert_step_trace_matches_json(&asset["step_trace"], &sample.step_trace);
        assert_result_archive_matches_json(&asset["result_archive"], &sample.result_archive);

        let diagnostics = asset["diagnostics"]
            .as_array()
            .expect("sample diagnostics should stay an array");
        assert_eq!(diagnostics.len(), sample.diagnostics.len());
        for (json_diagnostic, diagnostic) in diagnostics.iter().zip(sample.diagnostics.iter()) {
            assert_diagnostic_matches_json(json_diagnostic, diagnostic);
        }

        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(sample.workspace_entry.as_str())
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(sample.scheduler_entry.as_str())
        );
        assert_eq!(
            asset["project_entry"].as_str(),
            Some(sample.project_entry.as_str())
        );
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(sample.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(sample.version_tag));
        assert_eq!(asset["asset_path"].as_str(), Some(sample.asset_path));
    }

    #[test]
    fn test_ivp_teaching_sample_reference_links_stay_stable() {
        let sample = hala_ode_ivp_teaching_sample();
        let workspace_entry = hala_ode_workspace_entry();
        let report = hala_ode_acceptance_report();
        let foundation_packet = hala_ode_foundation_packet();
        let sample_json_asset = format!("{}.json", sample.asset_path);

        assert_eq!(sample.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(sample.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(sample.project_entry, workspace_entry.project_entry);
        assert_eq!(sample.schema_version, workspace_entry.schema_version);
        assert_eq!(sample.version_tag, workspace_entry.version_tag);
        assert!(workspace_entry
            .acceptance_sample_assets
            .iter()
            .any(|asset_path| *asset_path == sample_json_asset));

        assert!(sample.public);
        assert!(report
            .public_sample_ids
            .iter()
            .any(|sample_id| *sample_id == sample.sample_id.as_str()));

        let template_asset = foundation_packet
            .template_assets
            .iter()
            .find(|template| template.template_id == sample.sample_id.as_str())
            .expect("teaching sample template should stay registered");
        assert_eq!(template_asset.scenario, sample.scenario.as_str());
        assert_eq!(template_asset.workflow_id, sample.workflow_id.as_str());
        assert_eq!(
            template_asset.reference_profile,
            sample.reference_profile.as_str()
        );
        assert_eq!(template_asset.asset_path, sample.asset_path);

        let dynamics_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "dynamics_result_object_pack")
            .expect("dynamics result object pack should stay registered");
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.system_definition.asset_path));
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.result_archive.asset_path));

        let event_cache_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "time_advance_event_cache_pack")
            .expect("time advance event cache pack should stay registered");
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.initial_values.asset_path));
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.step_trace.asset_path));

        let gate_ids = foundation_packet
            .acceptance_gates
            .iter()
            .map(|gate| gate.gate_id)
            .collect::<Vec<_>>();
        for gate_id in sample.required_gate_ids.iter() {
            assert!(gate_ids.contains(&gate_id.as_str()));
        }
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(foundation_packet.diagnostic_tags)
        );

        let functional_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "functional_object_coverage")
            .expect("functional object coverage gate should stay registered");
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.system_definition.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.initial_values.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.step_trace.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.result_archive.asset_path));

        assert!(foundation_packet
            .workflows
            .iter()
            .any(|workflow| workflow.workflow_id == sample.workflow_id.as_str()));

        let teaching_error_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "teaching_and_reproduction_error")
            .expect("teaching and reproduction error gate should stay registered");
        assert!(teaching_error_gate
            .evidence_assets
            .contains(&sample.asset_path));
    }

    #[test]
    fn test_bvp_shooting_method_reproduction_exposes_typed_frozen_wrapper() {
        let sample = hala_ode_bvp_shooting_method_reproduction();

        assert_eq!(sample.pack_id, "ode_shooting_method_research_pack");
        assert_eq!(sample.sample_id, "bvp_shooting_method_reproduction");
        assert_eq!(
            sample.scenario,
            "BVP and shooting method research reproduction"
        );
        assert_eq!(sample.workflow_id, "shooting_method_reproduction");
        assert_eq!(
            sample.reference_profile,
            "sundials_result_interpretation_threshold"
        );
        assert!(sample.public);
        assert_eq!(
            sample.required_gate_ids,
            vec![
                "functional_object_coverage".to_owned(),
                "workflow_coverage".to_owned(),
                "teaching_and_reproduction_error".to_owned(),
            ]
        );
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(&HALA_ODE_DIAGNOSTIC_TAGS)
        );
        assert_eq!(
            sample.system_definition.parameter_bindings.len(),
            sample.system_definition.parameter_names.len()
        );
        assert_eq!(sample.system_definition.event_rule_contracts.len(), 1);
        assert_eq!(
            sample
                .step_trace
                .error_control_profile
                .as_ref()
                .map(|profile| profile.solver_name.as_str()),
            Some("radau")
        );
        assert_eq!(
            sample.result_archive.system_definition,
            sample.system_definition
        );
        assert_eq!(sample.result_archive.initial_values, sample.initial_values);
        assert_eq!(sample.result_archive.step_trace, sample.step_trace);
        assert_eq!(sample.result_archive.diagnostics, sample.diagnostics);
        assert_eq!(sample.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(sample.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(sample.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(sample.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(sample.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(
            sample.asset_path,
            "research_samples/bvp_shooting_method_reproduction"
        );
    }

    #[test]
    fn test_bvp_shooting_method_reproduction_matches_json_asset() {
        let sample = hala_ode_bvp_shooting_method_reproduction();
        let asset: Value = serde_json::from_str(HALA_ODE_BVP_SHOOTING_METHOD_REPRODUCTION_JSON)
            .expect("bvp shooting method reproduction JSON should stay valid");

        assert_eq!(asset["pack_id"].as_str(), Some(sample.pack_id.as_str()));
        assert_eq!(asset["sample_id"].as_str(), Some(sample.sample_id.as_str()));
        assert_eq!(asset["scenario"].as_str(), Some(sample.scenario.as_str()));
        assert_eq!(
            asset["workflow_id"].as_str(),
            Some(sample.workflow_id.as_str())
        );
        assert_eq!(
            asset["reference_profile"].as_str(),
            Some(sample.reference_profile.as_str())
        );
        assert_eq!(asset["public"].as_bool(), Some(sample.public));
        assert_eq!(
            json_string_array(&asset["required_gate_ids"]),
            sample.required_gate_ids
        );
        assert_eq!(
            json_string_array(&asset["expected_diagnostic_tags"]),
            sample.expected_diagnostic_tags
        );

        assert_system_definition_matches_json(
            &asset["system_definition"],
            &sample.system_definition,
        );
        assert_initial_values_matches_json(&asset["initial_values"], &sample.initial_values);
        assert_step_trace_matches_json(&asset["step_trace"], &sample.step_trace);
        assert_result_archive_matches_json(&asset["result_archive"], &sample.result_archive);

        let diagnostics = asset["diagnostics"]
            .as_array()
            .expect("sample diagnostics should stay an array");
        assert_eq!(diagnostics.len(), sample.diagnostics.len());
        for (json_diagnostic, diagnostic) in diagnostics.iter().zip(sample.diagnostics.iter()) {
            assert_diagnostic_matches_json(json_diagnostic, diagnostic);
        }

        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(sample.workspace_entry.as_str())
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(sample.scheduler_entry.as_str())
        );
        assert_eq!(
            asset["project_entry"].as_str(),
            Some(sample.project_entry.as_str())
        );
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(sample.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(sample.version_tag));
        assert_eq!(asset["asset_path"].as_str(), Some(sample.asset_path));
    }

    #[test]
    fn test_bvp_shooting_method_reproduction_reference_links_stay_stable() {
        let sample = hala_ode_bvp_shooting_method_reproduction();
        let workspace_entry = hala_ode_workspace_entry();
        let report = hala_ode_acceptance_report();
        let foundation_packet = hala_ode_foundation_packet();
        let sample_json_asset = format!("{}.json", sample.asset_path);

        assert_eq!(sample.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(sample.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(sample.project_entry, workspace_entry.project_entry);
        assert_eq!(sample.schema_version, workspace_entry.schema_version);
        assert_eq!(sample.version_tag, workspace_entry.version_tag);
        assert!(workspace_entry
            .acceptance_sample_assets
            .iter()
            .any(|asset_path| *asset_path == sample_json_asset));

        assert!(sample.public);
        assert!(report
            .public_sample_ids
            .iter()
            .any(|sample_id| *sample_id == sample.sample_id.as_str()));

        let template_asset = foundation_packet
            .template_assets
            .iter()
            .find(|template| template.asset_path == sample.asset_path)
            .expect("shooting reproduction template should stay registered");
        assert_eq!(template_asset.workflow_id, sample.workflow_id.as_str());
        assert_eq!(
            template_asset.reference_profile,
            sample.reference_profile.as_str()
        );
        assert_eq!(template_asset.asset_path, sample.asset_path);

        let dynamics_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "dynamics_result_object_pack")
            .expect("dynamics result object pack should stay registered");
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.system_definition.asset_path));
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.result_archive.asset_path));

        let event_cache_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "time_advance_event_cache_pack")
            .expect("time advance event cache pack should stay registered");
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.initial_values.asset_path));
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.step_trace.asset_path));

        let gate_ids = foundation_packet
            .acceptance_gates
            .iter()
            .map(|gate| gate.gate_id)
            .collect::<Vec<_>>();
        for gate_id in sample.required_gate_ids.iter() {
            assert!(gate_ids.contains(&gate_id.as_str()));
        }
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(foundation_packet.diagnostic_tags)
        );

        let functional_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "functional_object_coverage")
            .expect("functional object coverage gate should stay registered");
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.system_definition.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.initial_values.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.step_trace.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.result_archive.asset_path));

        assert!(foundation_packet
            .workflows
            .iter()
            .any(|workflow| workflow.workflow_id == sample.workflow_id.as_str()));

        let teaching_error_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "teaching_and_reproduction_error")
            .expect("teaching and reproduction error gate should stay registered");
        assert!(teaching_error_gate
            .evidence_assets
            .contains(&sample.asset_path));
    }

    #[test]
    fn test_industrial_operating_condition_regression_pack_exposes_typed_frozen_wrapper() {
        let sample = hala_ode_industrial_operating_condition_regression_pack();

        assert_eq!(
            sample.pack_id,
            "industrial_operating_condition_regression_pack"
        );
        assert_eq!(
            sample.sample_id,
            "industrial_operating_condition_regression_pack"
        );
        assert_eq!(
            sample.scenario,
            "Industrial operating-condition regression pack"
        );
        assert_eq!(sample.workflow_id, "event_rule_loading");
        assert_eq!(
            sample.reference_profile,
            "simulink_solver_capability_threshold"
        );
        assert!(sample.public);
        assert_eq!(
            sample.required_gate_ids,
            vec![
                "functional_object_coverage".to_owned(),
                "workflow_coverage".to_owned(),
                "frozen_baseline_throughput".to_owned(),
            ]
        );
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(&HALA_ODE_DIAGNOSTIC_TAGS)
        );
        assert_eq!(
            sample.system_definition.parameter_bindings.len(),
            sample.system_definition.parameter_names.len()
        );
        assert_eq!(sample.system_definition.event_rule_contracts.len(), 2);
        assert_eq!(
            sample
                .step_trace
                .error_control_profile
                .as_ref()
                .map(|profile| profile.solver_name.as_str()),
            Some("bdf")
        );
        assert_eq!(
            sample.result_archive.system_definition,
            sample.system_definition
        );
        assert_eq!(sample.result_archive.initial_values, sample.initial_values);
        assert_eq!(sample.result_archive.step_trace, sample.step_trace);
        assert_eq!(sample.result_archive.diagnostics, sample.diagnostics);
        assert_eq!(sample.result_archive.status, "event_terminal");
        assert_eq!(sample.step_trace.event_hits, 1);
        assert_eq!(sample.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(sample.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(sample.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(sample.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(sample.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(
            sample.asset_path,
            "regression_samples/industrial_operating_condition_regression_pack"
        );
    }

    #[test]
    fn test_industrial_operating_condition_regression_pack_matches_json_asset() {
        let sample = hala_ode_industrial_operating_condition_regression_pack();
        let asset: Value =
            serde_json::from_str(HALA_ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK_JSON)
                .expect("industrial regression pack JSON should stay valid");

        assert_eq!(asset["pack_id"].as_str(), Some(sample.pack_id.as_str()));
        assert_eq!(asset["sample_id"].as_str(), Some(sample.sample_id.as_str()));
        assert_eq!(asset["scenario"].as_str(), Some(sample.scenario.as_str()));
        assert_eq!(
            asset["workflow_id"].as_str(),
            Some(sample.workflow_id.as_str())
        );
        assert_eq!(
            asset["reference_profile"].as_str(),
            Some(sample.reference_profile.as_str())
        );
        assert_eq!(asset["public"].as_bool(), Some(sample.public));
        assert_eq!(
            json_string_array(&asset["required_gate_ids"]),
            sample.required_gate_ids
        );
        assert_eq!(
            json_string_array(&asset["expected_diagnostic_tags"]),
            sample.expected_diagnostic_tags
        );

        assert_system_definition_matches_json(
            &asset["system_definition"],
            &sample.system_definition,
        );
        assert_initial_values_matches_json(&asset["initial_values"], &sample.initial_values);
        assert_step_trace_matches_json(&asset["step_trace"], &sample.step_trace);
        assert_result_archive_matches_json(&asset["result_archive"], &sample.result_archive);

        let diagnostics = asset["diagnostics"]
            .as_array()
            .expect("sample diagnostics should stay an array");
        assert_eq!(diagnostics.len(), sample.diagnostics.len());
        for (json_diagnostic, diagnostic) in diagnostics.iter().zip(sample.diagnostics.iter()) {
            assert_diagnostic_matches_json(json_diagnostic, diagnostic);
        }

        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(sample.workspace_entry.as_str())
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(sample.scheduler_entry.as_str())
        );
        assert_eq!(
            asset["project_entry"].as_str(),
            Some(sample.project_entry.as_str())
        );
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(sample.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(sample.version_tag));
        assert_eq!(asset["asset_path"].as_str(), Some(sample.asset_path));
    }

    #[test]
    fn test_industrial_operating_condition_regression_pack_reference_links_stay_stable() {
        let sample = hala_ode_industrial_operating_condition_regression_pack();
        let workspace_entry = hala_ode_workspace_entry();
        let report = hala_ode_acceptance_report();
        let foundation_packet = hala_ode_foundation_packet();
        let baseline = hala_ode_foundation_frozen_cpu_baseline();
        let sample_json_asset = format!("{}.json", sample.asset_path);

        assert_eq!(sample.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(sample.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(sample.project_entry, workspace_entry.project_entry);
        assert_eq!(sample.schema_version, workspace_entry.schema_version);
        assert_eq!(sample.version_tag, workspace_entry.version_tag);
        assert!(workspace_entry
            .acceptance_sample_assets
            .iter()
            .any(|asset_path| *asset_path == sample_json_asset));

        assert!(sample.public);
        assert!(report
            .public_sample_ids
            .iter()
            .any(|sample_id| *sample_id == sample.sample_id.as_str()));

        let template_asset = foundation_packet
            .template_assets
            .iter()
            .find(|template| template.asset_path == sample.asset_path)
            .expect("industrial regression template should stay registered");
        assert_eq!(template_asset.workflow_id, sample.workflow_id.as_str());
        assert_eq!(
            template_asset.reference_profile,
            sample.reference_profile.as_str()
        );
        assert_eq!(template_asset.asset_path, sample.asset_path);

        let dynamics_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "dynamics_result_object_pack")
            .expect("dynamics result object pack should stay registered");
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.system_definition.asset_path));
        assert!(dynamics_pack
            .contained_assets
            .contains(&sample.result_archive.asset_path));

        let event_cache_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "time_advance_event_cache_pack")
            .expect("time advance event cache pack should stay registered");
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.initial_values.asset_path));
        assert!(event_cache_pack
            .contained_assets
            .contains(&sample.step_trace.asset_path));

        let regression_pack = foundation_packet
            .formal_asset_packs
            .iter()
            .find(|pack| pack.pack_id == "industrial_operating_condition_regression_pack")
            .expect("industrial regression asset pack should stay registered");
        assert_eq!(regression_pack.asset_path, sample.asset_path);
        assert!(regression_pack
            .contained_assets
            .contains(&sample.asset_path));
        assert!(regression_pack
            .contained_assets
            .contains(&baseline.asset_path));

        let gate_ids = foundation_packet
            .acceptance_gates
            .iter()
            .map(|gate| gate.gate_id)
            .collect::<Vec<_>>();
        for gate_id in sample.required_gate_ids.iter() {
            assert!(gate_ids.contains(&gate_id.as_str()));
        }
        assert_eq!(
            sample.expected_diagnostic_tags,
            slice_to_strings(foundation_packet.diagnostic_tags)
        );

        let functional_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "functional_object_coverage")
            .expect("functional object coverage gate should stay registered");
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.system_definition.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.initial_values.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.step_trace.asset_path));
        assert!(functional_gate
            .evidence_assets
            .contains(&sample.result_archive.asset_path));

        let workflow_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "workflow_coverage")
            .expect("workflow coverage gate should stay registered");
        assert!(workflow_gate
            .evidence_assets
            .contains(&sample.workflow_id.as_str()));

        let throughput_gate = foundation_packet
            .acceptance_gates
            .iter()
            .find(|gate| gate.gate_id == "frozen_baseline_throughput")
            .expect("frozen baseline throughput gate should stay registered");
        assert!(throughput_gate.evidence_assets.contains(&sample.asset_path));
        assert!(throughput_gate
            .evidence_assets
            .contains(&baseline.asset_path));
    }

    #[test]
    fn test_foundation_frozen_cpu_baseline_exposes_typed_frozen_semantics() {
        let baseline = hala_ode_foundation_frozen_cpu_baseline();

        assert_eq!(baseline.packet, HALA_ODE_CPU_BASELINE_PACKET);
        assert_eq!(baseline.stage, HalaOdeStage::FoundationFrozen);
        assert_eq!(
            baseline.asset_path,
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET
        );
        assert_eq!(
            baseline.reference_profile,
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_REFERENCE_PROFILE
        );
        assert_eq!(
            baseline.runtime_alignment.len(),
            HALA_ODE_RUNTIME_ALIGNMENT.len()
        );
        assert_eq!(baseline.runtime_alignment, &HALA_ODE_RUNTIME_ALIGNMENT);

        assert_eq!(baseline.baseline_metrics.len(), 3);
        assert_eq!(baseline.diagnostics.len(), 1);
        assert_eq!(baseline.diagnostics[0].code, "HALA_ODE_BASELINE_FROZEN");
        assert_eq!(baseline.diagnostics[0].severity, "info");
        assert_eq!(
            baseline.diagnostics[0].message,
            "foundation-frozen cpu baseline is ready for long-horizon regression and promotion comparisons"
        );
        assert_eq!(
            baseline.diagnostics[0].context.get("baseline_metric_count"),
            Some(&HalaOdeDiagnosticContextValue::Integer(3))
        );

        let state_steps = baseline.baseline_metrics[0];
        assert_eq!(state_steps.metric_id, "state_steps_per_second");
        assert_eq!(state_steps.value, 1_050_000.0);
        assert_eq!(state_steps.unit, "steps_per_second");
        assert_eq!(
            state_steps.workflow_id,
            "solver_selection_and_error_control"
        );
        assert_eq!(state_steps.solver_name, "dopri5");
        assert_eq!(state_steps.device, "cpu.scalar");

        let stiff_updates = baseline.baseline_metrics[1];
        assert_eq!(stiff_updates.metric_id, "stiff_step_updates_per_second");
        assert_eq!(stiff_updates.value, 420_000.0);
        assert_eq!(stiff_updates.unit, "steps_per_second");
        assert_eq!(stiff_updates.workflow_id, "event_rule_loading");
        assert_eq!(stiff_updates.solver_name, "bdf");
        assert_eq!(stiff_updates.device, "cpu.scalar");

        let parameter_scan = baseline.baseline_metrics[2];
        assert_eq!(parameter_scan.metric_id, "parameter_scan_cases_per_second");
        assert_eq!(parameter_scan.value, 180.0);
        assert_eq!(parameter_scan.unit, "cases_per_second");
        assert_eq!(
            parameter_scan.workflow_id,
            "solver_selection_and_error_control"
        );
        assert_eq!(parameter_scan.solver_name, "multi_run_baseline");
        assert_eq!(parameter_scan.device, "cpu.scalar");
    }

    #[test]
    fn test_foundation_frozen_cpu_baseline_matches_asset_registry() {
        let baseline = hala_ode_foundation_frozen_cpu_baseline();
        let registry_asset = hala_ode_asset("foundation_frozen_cpu_baseline").unwrap();
        let asset: Value = serde_json::from_str(HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON)
            .expect("foundation frozen cpu baseline JSON should stay valid");
        let assets = hala_ode_assets();

        assert_eq!(
            assets.get("foundation_frozen_cpu_baseline").copied(),
            Some(HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON)
        );
        assert!(registry_asset.contains(&format!("\"packet\": \"{}\"", baseline.packet)));
        assert!(registry_asset.contains(&format!("\"asset_path\": \"{}\"", baseline.asset_path)));
        assert!(registry_asset.contains(&format!(
            "\"reference_profile\": \"{}\"",
            baseline.reference_profile
        )));

        for runtime_alignment in baseline.runtime_alignment {
            assert!(registry_asset.contains(&format!("\"{}\"", runtime_alignment)));
        }

        for metric in baseline.baseline_metrics {
            assert!(registry_asset.contains(&format!("\"metric_id\": \"{}\"", metric.metric_id)));
            assert!(registry_asset.contains(&format!("\"value\": {}", metric.value)));
            assert!(registry_asset.contains(&format!("\"unit\": \"{}\"", metric.unit)));
            assert!(
                registry_asset.contains(&format!("\"workflow_id\": \"{}\"", metric.workflow_id))
            );
            assert!(
                registry_asset.contains(&format!("\"solver_name\": \"{}\"", metric.solver_name))
            );
            assert!(registry_asset.contains(&format!("\"device\": \"{}\"", metric.device)));
        }

        let diagnostics = asset["diagnostics"]
            .as_array()
            .expect("baseline diagnostics should stay an array");
        assert_eq!(diagnostics.len(), baseline.diagnostics.len());
        for (json_diagnostic, diagnostic) in diagnostics.iter().zip(baseline.diagnostics.iter()) {
            assert_diagnostic_matches_json(json_diagnostic, diagnostic);
        }
    }

    #[test]
    fn test_foundation_frozen_cpu_baseline_validator_accepts_frozen_baseline() {
        let baseline = hala_ode_foundation_frozen_cpu_baseline();

        assert_eq!(
            hala_ode_validate_foundation_frozen_cpu_baseline(&baseline).unwrap(),
            &baseline
        );
    }

    #[test]
    fn test_foundation_frozen_cpu_baseline_validator_rejects_reference_profile_drift() {
        let mut baseline = hala_ode_foundation_frozen_cpu_baseline();
        baseline.reference_profile = "simulink_solver_capability_threshold_drift";

        assert_eq!(
            hala_ode_validate_foundation_frozen_cpu_baseline(&baseline).unwrap_err(),
            "baseline.reference_profile must remain simulink_solver_capability_threshold"
                .to_owned()
        );
    }

    #[test]
    fn test_hardware_promotion_evaluation_exposes_typed_frozen_semantics() {
        let evaluation = hala_ode_hardware_promotion_evaluation();

        assert_eq!(evaluation.packet, HALA_ODE_HARDWARE_EVALUATION_PACKET);
        assert_eq!(evaluation.stage, HalaOdeStage::FoundationFrozen);
        assert_eq!(
            evaluation.asset_path,
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET
        );
        assert_eq!(
            evaluation.exit_rule,
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_EXIT_RULE
        );
        assert_eq!(evaluation.runtime_alignment, &HALA_ODE_RUNTIME_ALIGNMENT);
        assert_eq!(evaluation.promotion_candidates.len(), 3);

        let avx2 = evaluation.promotion_candidates[0];
        assert_eq!(avx2.lane, "avx2_batch_stepping");
        assert_eq!(avx2.baseline_metric_id, "state_steps_per_second");
        assert_eq!(avx2.baseline_value, 1_050_000.0);
        assert_eq!(avx2.candidate_value, 1_420_000.0);
        assert_eq!(
            avx2.promotion_condition,
            "candidate_value >= 1.25 * baseline_value"
        );
        assert!(avx2.user_visible_gain_required);
        assert_eq!(avx2.user_workflow, "solver_selection_and_error_control");

        let avx512 = evaluation.promotion_candidates[1];
        assert_eq!(avx512.lane, "avx512_jacobian_error_control");
        assert_eq!(avx512.baseline_metric_id, "stiff_step_updates_per_second");
        assert_eq!(avx512.baseline_value, 420_000.0);
        assert_eq!(avx512.candidate_value, 570_000.0);
        assert_eq!(
            avx512.promotion_condition,
            "candidate_value >= 1.25 * baseline_value"
        );
        assert!(avx512.user_visible_gain_required);
        assert_eq!(avx512.user_workflow, "event_rule_loading");

        let cuda = evaluation.promotion_candidates[2];
        assert_eq!(cuda.lane, "cuda_parameter_sweep");
        assert_eq!(cuda.baseline_metric_id, "parameter_scan_cases_per_second");
        assert_eq!(cuda.baseline_value, 180.0);
        assert_eq!(cuda.candidate_value, 840.0);
        assert_eq!(
            cuda.promotion_condition,
            "candidate_value >= 3.00 * baseline_value"
        );
        assert!(cuda.user_visible_gain_required);
        assert_eq!(cuda.user_workflow, "solver_selection_and_error_control");
    }

    #[test]
    fn test_hardware_promotion_evaluation_matches_asset_registry() {
        let evaluation = hala_ode_hardware_promotion_evaluation();
        let registry_asset = hala_ode_asset("hardware_promotion_evaluation").unwrap();
        let asset: Value = serde_json::from_str(HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON)
            .expect("hardware promotion evaluation JSON should stay valid");
        let assets = hala_ode_assets();

        assert_eq!(
            assets.get("hardware_promotion_evaluation").copied(),
            Some(HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON)
        );
        assert_eq!(asset["packet"].as_str(), Some(evaluation.packet));
        assert_eq!(asset["stage"].as_str(), Some(stage_name(evaluation.stage)));
        assert_eq!(asset["asset_path"].as_str(), Some(evaluation.asset_path));
        assert_eq!(asset["exit_rule"].as_str(), Some(evaluation.exit_rule));
        assert!(registry_asset.contains(&format!("\"packet\": \"{}\"", evaluation.packet)));
        assert!(registry_asset.contains(&format!("\"asset_path\": \"{}\"", evaluation.asset_path)));

        assert_eq!(
            json_string_array(&asset["runtime_alignment"]),
            slice_to_strings(evaluation.runtime_alignment)
        );

        let candidates = asset["promotion_candidates"]
            .as_array()
            .expect("promotion_candidates should stay an array");
        assert_eq!(candidates.len(), evaluation.promotion_candidates.len());
        for (json_candidate, candidate) in candidates
            .iter()
            .zip(evaluation.promotion_candidates.iter())
        {
            assert_eq!(json_candidate["lane"].as_str(), Some(candidate.lane));
            assert_eq!(
                json_candidate["baseline_metric_id"].as_str(),
                Some(candidate.baseline_metric_id)
            );
            assert_json_f64(&json_candidate["baseline_value"], candidate.baseline_value);
            assert_json_f64(
                &json_candidate["candidate_value"],
                candidate.candidate_value,
            );
            assert_eq!(
                json_candidate["promotion_condition"].as_str(),
                Some(candidate.promotion_condition)
            );
            assert_eq!(
                json_candidate["user_visible_gain_required"].as_bool(),
                Some(candidate.user_visible_gain_required)
            );
            assert_eq!(
                json_candidate["user_workflow"].as_str(),
                Some(candidate.user_workflow)
            );
        }
    }

    #[test]
    fn test_hardware_promotion_evaluation_validator_accepts_frozen_evaluation() {
        let evaluation = hala_ode_hardware_promotion_evaluation();

        assert_eq!(
            hala_ode_validate_hardware_promotion_evaluation(&evaluation).unwrap(),
            &evaluation
        );
    }

    #[test]
    fn test_hardware_promotion_evaluation_validator_rejects_runtime_alignment_drift() {
        const DRIFT_RUNTIME_ALIGNMENT: [&str; 1] = ["runtime_alignment_drift"];

        let mut evaluation = hala_ode_hardware_promotion_evaluation();
        evaluation.runtime_alignment = &DRIFT_RUNTIME_ALIGNMENT;

        assert_eq!(
            hala_ode_validate_hardware_promotion_evaluation(&evaluation).unwrap_err(),
            "evaluation.runtime_alignment must match the frozen runtime alignment".to_owned()
        );
    }

    #[test]
    fn test_foundation_backflow_contract_exposes_typed_frozen_semantics() {
        let contract = hala_ode_foundation_backflow_contract();

        assert_eq!(contract.packet, HALA_ODE_BACKFLOW_CONTRACT_PACKET);
        assert_eq!(contract.topic, HALA_ODE_BACKFLOW_TOPIC);
        assert_eq!(contract.stage, HalaOdeStage::FoundationFrozen);
        assert_eq!(contract.version_semantics, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(contract.asset_path, HALA_ODE_BACKFLOW_CONTRACT_ASSET);
        assert!(contract.foundation_freeze_ready);
        assert_eq!(contract.writeback_rule, HALA_ODE_BACKFLOW_WRITEBACK_RULE);
        assert_eq!(
            contract.shared_foundation_reuse_points,
            &HALA_ODE_SHARED_FOUNDATION_REUSE_POINTS
        );
        assert_eq!(
            contract.foundation_backflow_targets,
            &HALA_ODE_FOUNDATION_BACKFLOW_TARGETS
        );
        assert_eq!(
            contract.required_reuse_kinds,
            &HALA_ODE_REQUIRED_REUSE_KINDS
        );
        assert_eq!(contract.workflow_relationships, &HALA_ODE_WORKFLOWS);
        assert_eq!(contract.integration_targets, &HALA_ODE_INTEGRATION_TARGETS);
        assert_eq!(
            contract.shared_foundation_alignment,
            HALA_ODE_SHARED_FOUNDATION_ALIGNMENT
        );
        assert_eq!(contract.external_bridges, &HALA_ODE_EXTERNAL_BRIDGES);
        assert_eq!(
            contract.supporting_assets,
            &HALA_ODE_BACKFLOW_SUPPORTING_ASSETS
        );
    }

    #[test]
    fn test_foundation_backflow_contract_matches_json_asset() {
        let contract = hala_ode_foundation_backflow_contract();
        let asset: Value = serde_json::from_str(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON)
            .expect("foundation backflow contract JSON should stay valid");

        assert_eq!(asset["packet"].as_str(), Some(contract.packet));
        assert_eq!(asset["topic"].as_str(), Some(contract.topic));
        assert_eq!(asset["stage"].as_str(), Some(stage_name(contract.stage)));
        assert_eq!(
            asset["version_semantics"].as_str(),
            Some(contract.version_semantics)
        );
        assert_eq!(asset["asset_path"].as_str(), Some(contract.asset_path));
        assert_eq!(
            asset["foundation_freeze_ready"].as_bool(),
            Some(contract.foundation_freeze_ready)
        );
        assert_eq!(
            asset["writeback_rule"].as_str(),
            Some(contract.writeback_rule)
        );
        assert_eq!(
            json_string_array(&asset["foundation_backflow_targets"]),
            slice_to_strings(contract.foundation_backflow_targets)
        );
        assert_eq!(
            json_string_array(&asset["required_reuse_kinds"]),
            slice_to_strings(contract.required_reuse_kinds)
        );
        assert_eq!(
            json_string_array(&asset["integration_targets"]),
            slice_to_strings(contract.integration_targets)
        );
        assert_eq!(
            json_string_array(&asset["supporting_assets"]),
            slice_to_strings(contract.supporting_assets)
        );
        assert_eq!(
            asset["shared_foundation_alignment"]["runtime_error_model"].as_str(),
            Some(contract.shared_foundation_alignment.runtime_error_model)
        );
        assert_eq!(
            asset["shared_foundation_alignment"]["diagnostic_tags"].as_str(),
            Some(contract.shared_foundation_alignment.diagnostic_tags)
        );
        assert_eq!(
            asset["shared_foundation_alignment"]["allocator_and_object_pool"].as_str(),
            Some(
                contract
                    .shared_foundation_alignment
                    .allocator_and_object_pool
            )
        );
        assert_eq!(
            asset["shared_foundation_alignment"]["array_tensor_sparse_container"].as_str(),
            Some(
                contract
                    .shared_foundation_alignment
                    .array_tensor_sparse_container
            )
        );
        assert_eq!(
            asset["shared_foundation_alignment"]["numeric_special_core"].as_str(),
            Some(contract.shared_foundation_alignment.numeric_special_core)
        );

        let workflows = asset["workflow_relationships"]
            .as_array()
            .expect("workflow_relationships should be an array");
        assert_eq!(workflows.len(), contract.workflow_relationships.len());
        for (json_workflow, workflow) in
            workflows.iter().zip(contract.workflow_relationships.iter())
        {
            assert_eq!(
                json_workflow["workflow_id"].as_str(),
                Some(workflow.workflow_id)
            );
            assert_eq!(
                json_workflow["display_name"].as_str(),
                Some(workflow.display_name)
            );
            assert_eq!(
                json_string_array(&json_workflow["required_objects"]),
                slice_to_strings(workflow.required_objects)
            );
            assert_eq!(
                json_string_array(&json_workflow["outputs"]),
                slice_to_strings(workflow.outputs)
            );
            assert_eq!(
                json_workflow["commitment"].as_str(),
                Some(commitment_name(workflow.commitment))
            );
        }

        let reuse_points = asset["shared_foundation_reuse_points"]
            .as_array()
            .expect("shared_foundation_reuse_points should be an array");
        assert_eq!(
            reuse_points.len(),
            contract.shared_foundation_reuse_points.len()
        );
        for (json_reuse_point, reuse_point) in reuse_points
            .iter()
            .zip(contract.shared_foundation_reuse_points.iter())
        {
            assert_eq!(
                json_reuse_point["reuse_id"].as_str(),
                Some(reuse_point.reuse_id)
            );
            assert_eq!(
                json_reuse_point["foundation_owner"].as_str(),
                Some(reuse_point.foundation_owner)
            );
            assert_eq!(
                json_reuse_point["foundation_asset"].as_str(),
                Some(reuse_point.foundation_asset)
            );
            assert_eq!(
                json_reuse_point["reuse_kind"].as_str(),
                Some(reuse_point.reuse_kind)
            );
            assert_eq!(
                json_reuse_point["purpose"].as_str(),
                Some(reuse_point.purpose)
            );
            assert_eq!(
                json_string_array(&json_reuse_point["required_objects"]),
                slice_to_strings(reuse_point.required_objects)
            );
            assert_eq!(
                json_string_array(&json_reuse_point["workflow_lanes"]),
                slice_to_strings(reuse_point.workflow_lanes)
            );
            assert_eq!(
                json_string_array(&json_reuse_point["diagnostic_tags"]),
                slice_to_strings(reuse_point.diagnostic_tags)
            );
            assert_eq!(
                json_reuse_point["writeback_target"].as_str(),
                Some(reuse_point.writeback_target)
            );
            assert_eq!(
                json_reuse_point["commitment"].as_str(),
                Some(commitment_name(reuse_point.commitment))
            );
        }

        let external_bridges = asset["external_bridges"]
            .as_array()
            .expect("external_bridges should be an array");
        assert_eq!(external_bridges.len(), contract.external_bridges.len());
        for (json_bridge, bridge) in external_bridges
            .iter()
            .zip(contract.external_bridges.iter())
        {
            assert_eq!(json_bridge["bridge_id"].as_str(), Some(bridge.bridge_id));
            assert_eq!(json_bridge["upstream"].as_str(), Some(bridge.upstream));
            assert_eq!(json_bridge["scope"].as_str(), Some(bridge.scope));
            assert_eq!(
                json_bridge["commitment"].as_str(),
                Some(commitment_name(bridge.commitment))
            );
            assert_eq!(
                json_bridge["replacement_plan"].as_str(),
                Some(bridge.replacement_plan)
            );
            assert_eq!(
                json_bridge["exit_condition"].as_str(),
                Some(bridge.exit_condition)
            );
        }
    }

    #[test]
    fn test_foundation_backflow_contract_validator_accepts_frozen_contract() {
        let contract = hala_ode_foundation_backflow_contract();

        assert_eq!(
            hala_ode_validate_foundation_backflow_contract(&contract).unwrap(),
            &contract
        );
    }

    #[test]
    fn test_foundation_backflow_contract_validator_rejects_freeze_ready_drift() {
        let mut contract = hala_ode_foundation_backflow_contract();
        contract.foundation_freeze_ready = false;

        assert_eq!(
            hala_ode_validate_foundation_backflow_contract(&contract).unwrap_err(),
            "foundation_backflow_contract.foundation_freeze_ready must match the shared foundation backflow closure"
                .to_owned()
        );
    }

    #[test]
    fn test_acceptance_report_exposes_minimal_typed_wrapper() {
        let report = hala_ode_acceptance_report();
        let workspace_entry = hala_ode_workspace_entry();

        assert_eq!(report.report_id, HALA_ODE_ACCEPTANCE_REPORT_ID);
        assert_eq!(report.stage, HalaOdeStage::FoundationFrozen);
        assert!(report.overall_passed);
        assert_eq!(
            report.gate_results.len(),
            HALA_ODE_ACCEPTANCE_GATE_RESULTS.len()
        );
        assert_eq!(report.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(report.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(report.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(report.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(report.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(report.asset_path, HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH);
        assert_eq!(
            report.public_sample_ids,
            HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS
                .iter()
                .map(|asset_path| hala_ode_acceptance_public_sample_id(asset_path))
                .collect::<Vec<_>>()
        );
        assert_eq!(report.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(report.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(report.project_entry, workspace_entry.project_entry);

        for (gate_result, gate) in report
            .gate_results
            .iter()
            .zip(HALA_ODE_ACCEPTANCE_GATES.iter())
        {
            assert_eq!(gate_result.gate, *gate);
            assert!(gate_result.passed);
            assert_eq!(gate_result.diagnostics.len(), 1);
        }
    }

    #[test]
    fn test_acceptance_report_matches_json_asset() {
        let report = hala_ode_acceptance_report();
        let asset: Value = serde_json::from_str(HALA_ODE_ACCEPTANCE_REPORT_JSON)
            .expect("acceptance report JSON should stay valid");

        assert_eq!(asset["report_id"].as_str(), Some(report.report_id));
        assert_eq!(asset["stage"].as_str(), Some(stage_name(report.stage)));
        assert_eq!(
            asset["overall_passed"].as_bool(),
            Some(report.overall_passed)
        );

        let gate_results = asset["gate_results"]
            .as_array()
            .expect("gate_results should be an array");
        assert_eq!(gate_results.len(), report.gate_results.len());
        for (json_gate_result, gate_result) in gate_results.iter().zip(report.gate_results.iter()) {
            assert_eq!(
                json_gate_result["gate_id"].as_str(),
                Some(gate_result.gate.gate_id)
            );
            assert_eq!(
                json_gate_result["comparator"].as_str(),
                Some(gate_result.gate.comparator)
            );
            assert_json_f64(&json_gate_result["threshold"], gate_result.gate.threshold);
            assert_json_f64(
                &json_gate_result["observed_value"],
                gate_result.observed_value,
            );
            assert_eq!(
                json_gate_result["passed"].as_bool(),
                Some(gate_result.passed)
            );
            assert_eq!(
                json_string_array(&json_gate_result["evidence_assets"]),
                slice_to_strings(gate_result.gate.evidence_assets)
            );

            let diagnostics = json_gate_result["diagnostics"]
                .as_array()
                .expect("diagnostics should be an array");
            assert_eq!(diagnostics.len(), gate_result.diagnostics.len());
            for (json_diagnostic, diagnostic) in diagnostics.iter().zip(gate_result.diagnostics) {
                assert_eq!(json_diagnostic["code"].as_str(), Some(diagnostic.code));
                assert_eq!(
                    json_diagnostic["severity"].as_str(),
                    Some(diagnostic.severity)
                );
                assert_eq!(
                    json_diagnostic["message"].as_str(),
                    Some(diagnostic.message)
                );
            }
        }

        assert_eq!(
            json_string_array(&asset["public_sample_ids"]),
            report
                .public_sample_ids
                .iter()
                .map(|sample_id| (*sample_id).to_owned())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(report.workspace_entry)
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(report.scheduler_entry)
        );
        assert_eq!(asset["project_entry"].as_str(), Some(report.project_entry));
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(report.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(report.version_tag));
        assert_eq!(asset["asset_path"].as_str(), Some(report.asset_path));
    }

    #[test]
    fn test_acceptance_report_validator_accepts_frozen_report() {
        let report = hala_ode_acceptance_report();

        assert_eq!(
            hala_ode_validate_builtin_acceptance_report(&report).unwrap(),
            &report
        );
    }

    #[test]
    fn test_acceptance_report_validator_rejects_public_sample_order_drift() {
        let mut report = hala_ode_acceptance_report();
        report.public_sample_ids.reverse();

        assert_eq!(
            hala_ode_validate_builtin_acceptance_report(&report).unwrap_err(),
            "report.public_sample_ids must preserve the frozen public sample ordering"
        );
    }

    #[test]
    fn test_acceptance_report_keeps_foundation_and_workspace_links_stable() {
        let report = hala_ode_acceptance_report();
        let foundation_packet = hala_ode_foundation_packet();
        let workspace_entry = hala_ode_workspace_entry();

        assert_eq!(report.stage, foundation_packet.stage);
        assert_eq!(report.gate_results.len(), HALA_ODE_ACCEPTANCE_GATES.len());
        assert_eq!(
            report.gate_results.len(),
            foundation_packet.acceptance_gates.len()
        );
        assert_eq!(
            report
                .gate_results
                .iter()
                .map(|gate_result| gate_result.gate.gate_id)
                .collect::<Vec<_>>(),
            foundation_packet
                .acceptance_gates
                .iter()
                .map(|gate| gate.gate_id)
                .collect::<Vec<_>>()
        );
        for (gate_result, gate) in report
            .gate_results
            .iter()
            .zip(foundation_packet.acceptance_gates.iter())
        {
            assert_eq!(gate_result.gate, *gate);
        }

        assert_eq!(report.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(report.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(report.project_entry, workspace_entry.project_entry);
        assert_eq!(report.schema_version, workspace_entry.schema_version);
        assert_eq!(report.version_tag, workspace_entry.version_tag);
        assert_eq!(
            report.public_sample_ids.len(),
            workspace_entry.acceptance_sample_assets.len()
        );
        assert_eq!(
            report.public_sample_ids,
            workspace_entry
                .acceptance_sample_assets
                .iter()
                .map(|asset_path| hala_ode_acceptance_public_sample_id(asset_path))
                .collect::<Vec<_>>()
        );
    }

    #[test]
    fn test_workspace_bundle_exposes_minimal_typed_wrapper() {
        let bundle = hala_ode_workspace_bundle();
        let report = hala_ode_acceptance_report();
        let workspace_entry = hala_ode_workspace_entry();

        assert_eq!(bundle.bundle_id, HALA_ODE_WORKSPACE_BUNDLE_ID);
        assert_eq!(bundle.asset_path, HALA_ODE_WORKSPACE_BUNDLE_ASSET_PATH);
        assert_eq!(bundle.workspace_entry, workspace_entry.workspace_entry);
        assert_eq!(bundle.scheduler_entry, workspace_entry.scheduler_entry);
        assert_eq!(bundle.project_entry, workspace_entry.project_entry);
        assert_eq!(bundle.schema_version, workspace_entry.schema_version);
        assert_eq!(bundle.version_tag, workspace_entry.version_tag);
        assert_eq!(bundle.public_sample_ids, report.public_sample_ids);
        assert_eq!(bundle.records.len(), 6 + report.public_sample_ids.len());
        assert_eq!(
            bundle.records[0]["workspace_entry"].as_str(),
            Some(bundle.workspace_entry)
        );
        assert_eq!(
            bundle.records[1]["packet"].as_str(),
            Some(HALA_ODE_FOUNDATION_PACKET)
        );
        assert_eq!(
            bundle
                .records
                .iter()
                .skip(6)
                .map(|record| {
                    record["sample_id"]
                        .as_str()
                        .expect("public sample record should expose sample_id")
                })
                .collect::<Vec<_>>(),
            bundle.public_sample_ids
        );
    }

    #[test]
    fn test_workspace_bundle_matches_json_asset() {
        let bundle = hala_ode_workspace_bundle();
        let asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
            .expect("workspace bundle JSON should stay valid");

        assert_eq!(asset["bundle_id"].as_str(), Some(bundle.bundle_id));
        assert_eq!(asset["asset_path"].as_str(), Some(bundle.asset_path));
        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(bundle.workspace_entry)
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(bundle.scheduler_entry)
        );
        assert_eq!(asset["project_entry"].as_str(), Some(bundle.project_entry));
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(bundle.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(bundle.version_tag));
        assert_eq!(
            json_string_array(&asset["public_sample_ids"]),
            bundle
                .public_sample_ids
                .iter()
                .map(|sample_id| (*sample_id).to_owned())
                .collect::<Vec<_>>()
        );

        let records = asset["records"]
            .as_array()
            .expect("workspace bundle records should be an array");
        assert_eq!(records, &bundle.records);
    }

    #[test]
    fn test_workspace_bundle_validator_accepts_frozen_bundle() {
        let bundle = hala_ode_workspace_bundle();

        assert_eq!(
            hala_ode_validate_builtin_workspace_bundle(&bundle).unwrap(),
            &bundle
        );
    }

    #[test]
    fn test_load_builtin_workspace_bundle_round_trips_json_asset() {
        let bundle = hala_ode_load_builtin_workspace_bundle().unwrap();
        let asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
            .expect("workspace bundle JSON should stay valid");

        assert_eq!(bundle, hala_ode_workspace_bundle());
        assert_eq!(workspace_bundle_to_json(&bundle), asset);
    }

    #[test]
    fn test_workspace_bundle_from_value_rejects_public_sample_id_drift() {
        let mut asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
            .expect("workspace bundle JSON should stay valid");
        let public_sample_ids = asset["public_sample_ids"]
            .as_array_mut()
            .expect("workspace bundle public_sample_ids should be an array");
        public_sample_ids.swap(0, 1);

        assert_eq!(
            hala_ode_workspace_bundle_from_value(&asset).unwrap_err(),
            "workspace_bundle.public_sample_ids must match acceptance_report.public_sample_ids"
        );
    }

    #[test]
    fn test_workspace_bundle_from_value_rejects_record_order_drift() {
        let mut asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_BUNDLE_JSON)
            .expect("workspace bundle JSON should stay valid");
        let records = asset["records"]
            .as_array_mut()
            .expect("workspace bundle records should be an array");
        records.swap(0, 1);

        assert_eq!(
            hala_ode_workspace_bundle_from_value(&asset).unwrap_err(),
            "workspace_bundle.records must preserve the frozen workspace bundle ordering"
        );
    }

    #[test]
    fn test_workspace_bundle_validator_rejects_record_order_drift() {
        let mut bundle = hala_ode_workspace_bundle();
        bundle.records.swap(0, 1);

        assert_eq!(
            hala_ode_validate_builtin_workspace_bundle(&bundle).unwrap_err(),
            "workspace_bundle.records must preserve the frozen workspace bundle ordering"
        );
    }

    #[test]
    fn test_workspace_entry_exposes_minimal_typed_wrapper() {
        let entry = hala_ode_workspace_entry();

        assert_eq!(entry.entry_id, HALA_ODE_WORKSPACE_ENTRY_ID);
        assert_eq!(entry.packet, HALA_ODE_WORKSPACE_PACKET);
        assert_eq!(entry.schema_version, HALA_ODE_OBJECT_SCHEMA_VERSION);
        assert_eq!(entry.version_tag, HALA_ODE_OBJECT_VERSION_TAG);
        assert_eq!(entry.asset_path, HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH);
        assert_eq!(entry.workspace_entry, HALA_ODE_WORKSPACE_ENTRY);
        assert_eq!(entry.scheduler_entry, HALA_ODE_SCHEDULER_ENTRY);
        assert_eq!(entry.project_entry, HALA_ODE_PROJECT_ENTRY);
        assert_eq!(entry.integration_targets, &HALA_ODE_INTEGRATION_TARGETS);
        assert_eq!(entry.foundation_packet, hala_ode_foundation_packet());
        assert_eq!(
            entry.foundation_frozen_cpu_baseline,
            hala_ode_foundation_frozen_cpu_baseline()
        );
        assert_eq!(
            entry.hardware_promotion_evaluation,
            hala_ode_hardware_promotion_evaluation()
        );
        assert_eq!(
            entry.foundation_backflow_contract_asset,
            HALA_ODE_BACKFLOW_CONTRACT_ASSET
        );
        assert_eq!(
            entry.foundation_packet_asset,
            HALA_ODE_FOUNDATION_PACKET_ASSET
        );
        assert_eq!(
            entry.acceptance_report_asset,
            HALA_ODE_ACCEPTANCE_REPORT_ASSET
        );
        assert_eq!(
            entry.acceptance_sample_assets,
            &HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS
        );
        assert_eq!(
            entry.foundation_frozen_cpu_baseline_asset,
            HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET
        );
        assert_eq!(
            entry.hardware_promotion_evaluation_asset,
            HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET
        );
        assert_eq!(entry.frozen_objects, &HALA_ODE_FROZEN_OBJECTS);
        assert_eq!(entry.public_capabilities, &HALA_ODE_PUBLIC_CAPABILITIES);
        assert_eq!(
            entry.internal_validation_only_capabilities,
            &HALA_ODE_INTERNAL_VALIDATION_CAPABILITIES
        );
        assert_eq!(
            entry.capability_contract_count,
            HALA_ODE_CAPABILITY_CONTRACTS.len()
        );
    }

    #[test]
    fn test_workspace_entry_validator_accepts_frozen_entry() {
        let entry = hala_ode_workspace_entry();

        assert_eq!(hala_ode_validate_workspace_entry(&entry).unwrap(), &entry);
    }

    #[test]
    fn test_workspace_entry_validator_rejects_acceptance_sample_asset_order_drift() {
        let entry = hala_ode_workspace_entry();
        let drifted_assets: &'static [&'static str] = Box::leak(
            vec![
                HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS[1],
                HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS[0],
                HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS[2],
            ]
            .into_boxed_slice(),
        );
        let drifted_entry = HalaOdeWorkspaceEntry {
            acceptance_sample_assets: drifted_assets,
            ..entry.clone()
        };

        assert_eq!(
            hala_ode_validate_workspace_entry(&drifted_entry).unwrap_err(),
            "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
        );
    }

    #[test]
    fn test_workspace_entry_matches_json_asset() {
        let entry = hala_ode_workspace_entry();
        let asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");

        assert_eq!(asset["entry_id"].as_str(), Some(entry.entry_id));
        assert_eq!(asset["packet"].as_str(), Some(entry.packet));
        assert_eq!(
            asset["schema_version"].as_u64(),
            Some(entry.schema_version.into())
        );
        assert_eq!(asset["version_tag"].as_str(), Some(entry.version_tag));
        assert_eq!(asset["asset_path"].as_str(), Some(entry.asset_path));
        assert_eq!(
            asset["workspace_entry"].as_str(),
            Some(entry.workspace_entry)
        );
        assert_eq!(
            asset["scheduler_entry"].as_str(),
            Some(entry.scheduler_entry)
        );
        assert_eq!(asset["project_entry"].as_str(), Some(entry.project_entry));
        assert_eq!(
            json_string_array(&asset["integration_targets"]),
            slice_to_strings(entry.integration_targets)
        );
        assert_eq!(
            asset["foundation_backflow_contract_asset"].as_str(),
            Some(entry.foundation_backflow_contract_asset)
        );
        assert_eq!(
            asset["foundation_packet_asset"].as_str(),
            Some(entry.foundation_packet_asset)
        );
        assert_eq!(
            asset["acceptance_report_asset"].as_str(),
            Some(entry.acceptance_report_asset)
        );
        assert_eq!(
            json_string_array(&asset["acceptance_sample_assets"]),
            slice_to_strings(entry.acceptance_sample_assets)
        );
        assert_eq!(
            asset["foundation_frozen_cpu_baseline_asset"].as_str(),
            Some(entry.foundation_frozen_cpu_baseline_asset)
        );
        assert_eq!(
            asset["hardware_promotion_evaluation_asset"].as_str(),
            Some(entry.hardware_promotion_evaluation_asset)
        );
        assert_eq!(
            json_string_array(&asset["frozen_objects"]),
            slice_to_strings(entry.frozen_objects)
        );
        assert_eq!(
            json_string_array(&asset["public_capabilities"]),
            slice_to_strings(entry.public_capabilities)
        );
        assert_eq!(
            json_string_array(&asset["internal_validation_only_capabilities"]),
            slice_to_strings(entry.internal_validation_only_capabilities)
        );
        assert_eq!(
            asset["capability_contract_count"].as_u64(),
            Some(entry.capability_contract_count as u64)
        );

        let foundation_packet = &asset["foundation_packet"];
        assert_eq!(
            foundation_packet["packet"].as_str(),
            Some(entry.foundation_packet.packet)
        );
        assert_eq!(
            foundation_packet["stage"].as_str(),
            Some(stage_name(entry.foundation_packet.stage))
        );
        assert_eq!(
            foundation_packet["version_semantics"].as_str(),
            Some(entry.foundation_packet.version_semantics)
        );
        assert_eq!(
            json_string_array(&foundation_packet["foundation_backflow_targets"]),
            slice_to_strings(entry.foundation_packet.foundation_backflow_targets)
        );
        assert_eq!(
            foundation_packet["backflow_contract_asset"].as_str(),
            Some(entry.foundation_packet.backflow_contract_asset)
        );
        assert_eq!(
            foundation_packet["workflows"]
                .as_array()
                .expect("workflows should be an array")
                .len(),
            entry.foundation_packet.workflows.len()
        );
        assert_eq!(
            foundation_packet["shared_foundation_reuse_points"]
                .as_array()
                .expect("shared_foundation_reuse_points should be an array")
                .len(),
            entry.foundation_packet.shared_foundation_reuse_points.len()
        );
        assert_eq!(
            foundation_packet["workflows"]
                .as_array()
                .unwrap()
                .iter()
                .map(|workflow| workflow["workflow_id"].as_str().unwrap())
                .collect::<Vec<_>>(),
            entry
                .foundation_packet
                .workflows
                .iter()
                .map(|workflow| workflow.workflow_id)
                .collect::<Vec<_>>()
        );
        assert_eq!(
            foundation_packet["shared_foundation_reuse_points"]
                .as_array()
                .unwrap()
                .iter()
                .map(|reuse_point| reuse_point["reuse_id"].as_str().unwrap())
                .collect::<Vec<_>>(),
            entry
                .foundation_packet
                .shared_foundation_reuse_points
                .iter()
                .map(|reuse_point| reuse_point.reuse_id)
                .collect::<Vec<_>>()
        );
        assert_eq!(
            foundation_packet["shared_foundation_reuse_points"]
                .as_array()
                .unwrap()
                .iter()
                .map(|reuse_point| reuse_point["writeback_target"].as_str().unwrap())
                .collect::<Vec<_>>(),
            entry
                .foundation_packet
                .shared_foundation_reuse_points
                .iter()
                .map(|reuse_point| reuse_point.writeback_target)
                .collect::<Vec<_>>()
        );

        let foundation_frozen_cpu_baseline = &asset["foundation_frozen_cpu_baseline"];
        assert_eq!(
            foundation_frozen_cpu_baseline["packet"].as_str(),
            Some(entry.foundation_frozen_cpu_baseline.packet)
        );
        assert_eq!(
            foundation_frozen_cpu_baseline["stage"].as_str(),
            Some(stage_name(entry.foundation_frozen_cpu_baseline.stage))
        );
        assert_eq!(
            foundation_frozen_cpu_baseline["asset_path"].as_str(),
            Some(entry.foundation_frozen_cpu_baseline.asset_path)
        );
        assert_eq!(
            foundation_frozen_cpu_baseline["reference_profile"].as_str(),
            Some(entry.foundation_frozen_cpu_baseline.reference_profile)
        );

        let hardware_promotion_evaluation = &asset["hardware_promotion_evaluation"];
        assert_eq!(
            hardware_promotion_evaluation["packet"].as_str(),
            Some(entry.hardware_promotion_evaluation.packet)
        );
        assert_eq!(
            hardware_promotion_evaluation["stage"].as_str(),
            Some(stage_name(entry.hardware_promotion_evaluation.stage))
        );
        assert_eq!(
            hardware_promotion_evaluation["asset_path"].as_str(),
            Some(entry.hardware_promotion_evaluation.asset_path)
        );
        assert_eq!(
            hardware_promotion_evaluation["exit_rule"].as_str(),
            Some(entry.hardware_promotion_evaluation.exit_rule)
        );
        assert_eq!(
            json_string_array(&hardware_promotion_evaluation["runtime_alignment"]),
            slice_to_strings(entry.hardware_promotion_evaluation.runtime_alignment)
        );
        assert_eq!(
            hardware_promotion_evaluation["promotion_candidates"]
                .as_array()
                .expect("promotion_candidates should be an array")
                .len(),
            entry
                .hardware_promotion_evaluation
                .promotion_candidates
                .len()
        );
    }

    #[test]
    fn test_workspace_entry_asset_references_bind_typed_payload_asset_paths() {
        let entry = hala_ode_workspace_entry();
        let workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let foundation_packet_asset: Value = serde_json::from_str(HALA_ODE_FOUNDATION_PACKET_JSON)
            .expect("foundation packet JSON should stay valid");
        let foundation_backflow_contract_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON)
                .expect("foundation backflow contract JSON should stay valid");
        let acceptance_report_asset: Value = serde_json::from_str(HALA_ODE_ACCEPTANCE_REPORT_JSON)
            .expect("acceptance report JSON should stay valid");
        let foundation_frozen_cpu_baseline_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON)
                .expect("cpu baseline JSON should stay valid");
        let hardware_promotion_evaluation_asset: Value =
            serde_json::from_str(HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON)
                .expect("hardware promotion JSON should stay valid");
        let acceptance_sample_archive_assets = acceptance_sample_archive_assets();

        assert_eq!(
            workspace_entry_packet_reference_binding_error(
                &workspace_asset,
                "foundation_packet_asset",
                entry.foundation_packet_asset,
                &foundation_packet_asset,
                "foundation_packet",
                HALA_ODE_FOUNDATION_PACKET,
            ),
            None
        );
        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "foundation_backflow_contract_asset",
                entry.foundation_backflow_contract_asset,
                &foundation_backflow_contract_asset,
                "foundation_backflow_contract",
                HALA_ODE_BACKFLOW_CONTRACT_ASSET,
            ),
            None
        );
        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "acceptance_report_asset",
                entry.acceptance_report_asset,
                &acceptance_report_asset,
                "acceptance_report",
                HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH,
            ),
            None
        );
        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "foundation_frozen_cpu_baseline_asset",
                entry.foundation_frozen_cpu_baseline_asset,
                &foundation_frozen_cpu_baseline_asset,
                "foundation_frozen_cpu_baseline",
                entry.foundation_frozen_cpu_baseline.asset_path,
            ),
            None
        );
        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "hardware_promotion_evaluation_asset",
                entry.hardware_promotion_evaluation_asset,
                &hardware_promotion_evaluation_asset,
                "hardware_promotion_evaluation",
                entry.hardware_promotion_evaluation.asset_path,
            ),
            None
        );
        assert_eq!(
            workspace_entry_acceptance_sample_asset_binding_error(
                &workspace_asset,
                entry.acceptance_sample_assets,
                &acceptance_sample_archive_assets,
            ),
            None
        );
        assert_eq!(
            workspace_entry_backflow_contract_packet_binding_error(
                entry.foundation_backflow_contract_asset,
                &foundation_packet_asset,
            ),
            None
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_foundation_packet_asset_reference() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let foundation_packet_asset: Value = serde_json::from_str(HALA_ODE_FOUNDATION_PACKET_JSON)
            .expect("foundation packet JSON should stay valid");

        workspace_asset["foundation_packet_asset"] =
            Value::String("acceptance_report.json".to_owned());

        assert_eq!(
            workspace_entry_packet_reference_binding_error(
                &workspace_asset,
                "foundation_packet_asset",
                HALA_ODE_FOUNDATION_PACKET_ASSET,
                &foundation_packet_asset,
                "foundation_packet",
                HALA_ODE_FOUNDATION_PACKET,
            ),
            Some(
                "foundation_packet_asset must equal the frozen asset reference foundation_packet.json"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_workspace_entry_identity() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");

        workspace_asset["workspace_entry"] =
            Value::String("hala.workspace.ode_ivp.drift".to_owned());

        assert_eq!(
            workspace_entry_frozen_object_binding_error(
                &workspace_asset,
                "workspace_entry",
                HALA_ODE_WORKSPACE_ENTRY,
            ),
            Some(
                "workspace_entry.workspace_entry must equal the frozen workspace entry hala.workspace.ode_ivp"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_scheduler_entry_identity() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");

        workspace_asset["scheduler_entry"] =
            Value::String("hala.scheduler.ode_ivp.drift".to_owned());

        assert_eq!(
            workspace_entry_frozen_object_binding_error(
                &workspace_asset,
                "scheduler_entry",
                HALA_ODE_SCHEDULER_ENTRY,
            ),
            Some(
                "workspace_entry.scheduler_entry must equal the frozen scheduler entry hala.scheduler.ode_ivp"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_project_entry_identity() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");

        workspace_asset["project_entry"] = Value::String("hala.project.ode_ivp.drift".to_owned());

        assert_eq!(
            workspace_entry_frozen_object_binding_error(
                &workspace_asset,
                "project_entry",
                HALA_ODE_PROJECT_ENTRY,
            ),
            Some(
                "workspace_entry.project_entry must equal the frozen project entry hala.project.ode_ivp"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_workspace_asset_path() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");

        workspace_asset["asset_path"] =
            Value::String("desktop_shell.workspace/ode_ivp_workspace_entry_drift".to_owned());

        assert_eq!(
            workspace_entry_frozen_object_binding_error(
                &workspace_asset,
                "asset_path",
                HALA_ODE_WORKSPACE_ENTRY_ASSET_PATH,
            ),
            Some(
                "workspace_entry.asset_path must equal the frozen asset path desktop_shell.workspace/ode_ivp_workspace_entry"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_foundation_packet_packet_binding() {
        let workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let mut foundation_packet_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_PACKET_JSON)
                .expect("foundation packet JSON should stay valid");

        foundation_packet_asset["packet"] = Value::String("P1-ODE-FOUNDATION-DRIFT".to_owned());

        assert_eq!(
            workspace_entry_packet_reference_binding_error(
                &workspace_asset,
                "foundation_packet_asset",
                HALA_ODE_FOUNDATION_PACKET_ASSET,
                &foundation_packet_asset,
                "foundation_packet",
                HALA_ODE_FOUNDATION_PACKET,
            ),
            Some(
                "foundation_packet.packet must equal the frozen packet id P1-ODE-FOUNDATION-001"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_acceptance_report_asset_reference() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let acceptance_report_asset: Value = serde_json::from_str(HALA_ODE_ACCEPTANCE_REPORT_JSON)
            .expect("acceptance report JSON should stay valid");

        workspace_asset["acceptance_report_asset"] =
            Value::String("foundation_packet.json".to_owned());

        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "acceptance_report_asset",
                HALA_ODE_ACCEPTANCE_REPORT_ASSET,
                &acceptance_report_asset,
                "acceptance_report",
                HALA_ODE_ACCEPTANCE_REPORT_ASSET_PATH,
            ),
            Some(
                "acceptance_report_asset must equal the frozen asset reference acceptance_report.json"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_backflow_contract_asset_reference() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let foundation_backflow_contract_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON)
                .expect("foundation backflow contract JSON should stay valid");

        workspace_asset["foundation_backflow_contract_asset"] =
            Value::String("foundation_packet.json".to_owned());

        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "foundation_backflow_contract_asset",
                HALA_ODE_BACKFLOW_CONTRACT_ASSET,
                &foundation_backflow_contract_asset,
                "foundation_backflow_contract",
                HALA_ODE_BACKFLOW_CONTRACT_ASSET,
            ),
            Some(
                "foundation_backflow_contract_asset must equal the frozen asset reference documentation/foundation_backflow_contract.json"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_backflow_contract_asset_path_binding() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let mut foundation_backflow_contract_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON)
                .expect("foundation backflow contract JSON should stay valid");

        foundation_backflow_contract_asset["asset_path"] =
            Value::String("documentation/foundation_backflow_contract_drift.json".to_owned());
        workspace_asset["foundation_backflow_contract_asset"] =
            Value::String("documentation/foundation_backflow_contract_drift.json".to_owned());

        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "foundation_backflow_contract_asset",
                "documentation/foundation_backflow_contract_drift.json",
                &foundation_backflow_contract_asset,
                "foundation_backflow_contract",
                HALA_ODE_BACKFLOW_CONTRACT_ASSET,
            ),
            Some(
                "foundation_backflow_contract.asset_path must equal the frozen asset path documentation/foundation_backflow_contract.json"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_acceptance_sample_asset_binding() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let acceptance_sample_archive_assets = acceptance_sample_archive_assets();

        workspace_asset["acceptance_sample_assets"] = Value::Array(vec![
            Value::String(acceptance_sample_archive_assets[1].clone()),
            Value::String(acceptance_sample_archive_assets[0].clone()),
            Value::String(acceptance_sample_archive_assets[2].clone()),
        ]);

        assert_eq!(
            workspace_entry_acceptance_sample_asset_binding_error(
                &workspace_asset,
                &HALA_ODE_ACCEPTANCE_SAMPLE_ASSETS,
                &acceptance_sample_archive_assets,
            ),
            Some(
                "acceptance_sample_assets must preserve acceptance_samples asset_path order and json archive names"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_public_capability_binding() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let entry = hala_ode_workspace_entry();

        workspace_asset["public_capabilities"] = Value::Array(vec![
            Value::String("foundation_frozen_cpu_baseline_profile".to_owned()),
            Value::String("ode_acceptance_report_generation".to_owned()),
        ]);

        assert_eq!(
            workspace_entry_string_list_binding_error(
                &workspace_asset,
                "public_capabilities",
                entry.foundation_packet.public_capabilities,
                "workspace_entry public_capabilities must match the foundation packet",
            ),
            Some("workspace_entry public_capabilities must match the foundation packet".to_owned())
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_internal_validation_only_capability_binding() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let entry = hala_ode_workspace_entry();

        workspace_asset["internal_validation_only_capabilities"] =
            Value::Array(vec![Value::String(
                "ode_internal_validation_missing".to_owned(),
            )]);

        assert_eq!(
            workspace_entry_string_list_binding_error(
                &workspace_asset,
                "internal_validation_only_capabilities",
                entry.foundation_packet.internal_validation_only_capabilities,
                "workspace_entry internal_validation_only_capabilities must match the foundation packet",
            ),
            Some(
                "workspace_entry internal_validation_only_capabilities must match the foundation packet"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_capability_contract_count() {
        let mut workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let entry = hala_ode_workspace_entry();

        workspace_asset["capability_contract_count"] = Value::Number(serde_json::Number::from(
            (entry.capability_contract_count - 1) as u64,
        ));

        assert_eq!(
            workspace_entry_capability_contract_count_binding_error(
                &workspace_asset,
                entry.foundation_packet.capability_contracts.len(),
            ),
            Some("capability_contract_count must match the frozen foundation packet".to_owned())
        );
    }

    #[test]
    fn test_filtered_capability_contract_helpers_match_frozen_boundary() {
        let entry = hala_ode_workspace_entry();
        let public_contracts = hala_ode_public_capability_contracts();
        let internal_contracts = hala_ode_internal_validation_capability_contracts();

        assert_eq!(
            public_contracts
                .iter()
                .map(|contract| contract.capability_id)
                .collect::<Vec<_>>(),
            entry.public_capabilities
        );
        assert_eq!(
            internal_contracts
                .iter()
                .map(|contract| contract.capability_id)
                .collect::<Vec<_>>(),
            entry.internal_validation_only_capabilities
        );
        assert!(public_contracts
            .iter()
            .all(|contract| { contract.commitment == HalaOdeCommitmentLevel::PublicMainline }));
        assert!(internal_contracts
            .iter()
            .all(|contract| { contract.commitment == HalaOdeCommitmentLevel::InternalValidation }));
        assert_eq!(
            public_contracts.len() + internal_contracts.len(),
            entry.capability_contract_count
        );
    }

    #[test]
    fn test_workspace_entry_rejects_backflow_contract_asset_packet_mismatch() {
        let entry = hala_ode_workspace_entry();
        let mut foundation_packet_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_PACKET_JSON)
                .expect("foundation packet JSON should stay valid");

        foundation_packet_asset["backflow_contract_asset"] =
            Value::String("documentation/foundation_backflow_contract_drift.json".to_owned());

        assert_eq!(
            workspace_entry_backflow_contract_packet_binding_error(
                entry.foundation_backflow_contract_asset,
                &foundation_packet_asset,
            ),
            Some(
                "workspace_entry foundation_backflow_contract_asset must match the foundation packet"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_frozen_cpu_baseline_asset_path_binding() {
        let workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let mut foundation_frozen_cpu_baseline_asset: Value =
            serde_json::from_str(HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_JSON)
                .expect("cpu baseline JSON should stay valid");

        foundation_frozen_cpu_baseline_asset["asset_path"] =
            Value::String("performance_profiles/foundation_frozen_cpu_baseline_drift".to_owned());

        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "foundation_frozen_cpu_baseline_asset",
                HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ARCHIVE_ASSET,
                &foundation_frozen_cpu_baseline_asset,
                "foundation_frozen_cpu_baseline",
                HALA_ODE_FOUNDATION_FROZEN_CPU_BASELINE_ASSET,
            ),
            Some(
                "foundation_frozen_cpu_baseline.asset_path must equal the frozen asset path performance_profiles/foundation_frozen_cpu_baseline"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_workspace_entry_rejects_mismatched_hardware_promotion_asset_path_binding() {
        let workspace_asset: Value = serde_json::from_str(HALA_ODE_WORKSPACE_ENTRY_JSON)
            .expect("workspace entry JSON should stay valid");
        let mut hardware_promotion_evaluation_asset: Value =
            serde_json::from_str(HALA_ODE_HARDWARE_PROMOTION_EVALUATION_JSON)
                .expect("hardware promotion JSON should stay valid");

        hardware_promotion_evaluation_asset["asset_path"] =
            Value::String("performance_profiles/hardware_promotion_evaluation_drift".to_owned());

        assert_eq!(
            workspace_entry_asset_reference_binding_error(
                &workspace_asset,
                "hardware_promotion_evaluation_asset",
                HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ARCHIVE_ASSET,
                &hardware_promotion_evaluation_asset,
                "hardware_promotion_evaluation",
                HALA_ODE_HARDWARE_PROMOTION_EVALUATION_ASSET,
            ),
            Some(
                "hardware_promotion_evaluation.asset_path must equal the frozen asset path performance_profiles/hardware_promotion_evaluation"
                    .to_owned()
            )
        );
    }

    #[test]
    fn test_asset_registry_exposes_frozen_assets() {
        let assets = hala_ode_assets();
        assert_eq!(assets.len(), hala_ode_asset_names().len());
        assert!(assets.contains_key("foundation_packet"));
        assert!(assets.contains_key("workspace_entry"));
        assert!(assets.contains_key("foundation_backflow_contract"));
        assert!(assets.contains_key("acceptance_report"));
        assert!(assets.contains_key("workspace_bundle"));
        assert!(assets.contains_key("ivp_teaching_sample"));
        assert_eq!(
            assets.get("workspace_entry").copied(),
            Some(HALA_ODE_WORKSPACE_ENTRY_JSON)
        );
        assert_eq!(
            assets.get("foundation_backflow_contract").copied(),
            Some(HALA_ODE_FOUNDATION_BACKFLOW_CONTRACT_JSON)
        );
        assert_eq!(
            assets.get("workspace_bundle").copied(),
            Some(HALA_ODE_WORKSPACE_BUNDLE_JSON)
        );
        assert!(hala_ode_asset("foundation_frozen_cpu_baseline")
            .unwrap()
            .contains(HALA_ODE_CPU_BASELINE_PACKET));
        assert!(hala_ode_asset("hardware_promotion_evaluation")
            .unwrap()
            .contains(HALA_ODE_HARDWARE_EVALUATION_PACKET));
    }
}
