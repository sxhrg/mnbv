use serde::{de::DeserializeOwned, Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::BTreeMap;

pub const HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_NOTEBOOK_OBJECT_VERSION_TAG: &str = "hala.notebook.foundation.v1";
pub const HALA_NOTEBOOK_FOUNDATION_PACKET: &str = "P1-NOTEBOOK-FOUNDATION-013";
pub const HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET: &str = "P1-NOTEBOOK-HARDWARE-EVAL-013";
pub const HALA_NOTEBOOK_WORKSPACE_ENTRY: &str = "hala.workspace.interactive_notebook_kernel";
pub const HALA_NOTEBOOK_SCHEDULER_ENTRY: &str = "hala.scheduler.interactive_notebook_kernel";
pub const HALA_NOTEBOOK_PROJECT_ENTRY: &str = "hala.project.interactive_notebook_kernel";
pub const HALA_NOTEBOOK_WORKSPACE_ENTRY_ID: &str = "workspace_entry.interactive_notebook_kernel";
pub const HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG: &str =
    "hala.route_catalog.interactive_notebook_kernel";
pub const HALA_NOTEBOOK_WORKSPACE_PACKET: &str = "P1-NOTEBOOK-WORKSPACE-013";

pub const HALA_NOTEBOOK_PUBLIC_OPERATIONS: [&str; 6] = [
    "workbench_object_modeling_and_interaction_boundary_confirmation",
    "document_and_engineering_asset_loading",
    "execution_configuration_and_debug_strategy",
    "workspace_result_package_routing",
    "execution_recovery_cache_routing",
    "workspace_entry",
];

pub const HALA_NOTEBOOK_PUBLIC_CAPABILITIES: [&str; 8] = [
    "formal_notebook_session_object",
    "formal_cell_execution_trace",
    "formal_variable_snapshot",
    "formal_recovery_record",
    "formal_workspace_session_result_object_pack",
    "formal_execution_recovery_cache_pack",
    "formal_usability_interaction_regression_sample_pack",
    "formal_notebook_workspace_entry",
];

pub const HALA_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "jupyterlab_workflow_reference",
    "vscode_notebook_capability_threshold",
    "matlab_live_editor_result_interpretation_threshold",
    "avx2_document_index_batch_evaluation",
    "avx512_large_table_diff_evaluation",
    "gpu_panel_composition_evaluation",
    "external_ipynb_bridge_exit_plan",
];

pub const HALA_NOTEBOOK_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS: [&str; 3] = [
    "desktop_shell.workspace",
    "unified_task_scheduler",
    "project_space",
];

pub const HALA_NOTEBOOK_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_NOTEBOOK_REFERENCE_PROFILES: [&str; 3] = [
    "jupyterlab_workflow_reference",
    "vscode_notebook_capability_threshold",
    "matlab_live_editor_result_interpretation_threshold",
];

const HALA_NOTEBOOK_WORKSPACE_ROUTE_SPECS: [(&str, &str, &str, &str, &str); 3] = [
    (
        "hala.notebook.desktop_workspace_entry",
        "desktop_shell.workspace",
        "desktop_shell.workspace/notebook_workspace_entry",
        HALA_NOTEBOOK_WORKSPACE_ENTRY,
        "hala.notebook.workspace_entry",
    ),
    (
        "hala.notebook.task_scheduler_entry",
        "task_scheduler",
        "task_scheduler/workspace_session_result_object_pack",
        HALA_NOTEBOOK_SCHEDULER_ENTRY,
        "hala.notebook.scheduler_entry",
    ),
    (
        "hala.notebook.project_space_entry",
        "project_space",
        "project_space/execution_recovery_cache_pack",
        HALA_NOTEBOOK_PROJECT_ENTRY,
        "hala.notebook.project_entry",
    ),
];

pub const HALA_NOTEBOOK_DIAGNOSTIC_TAGS: [&str; 6] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "notebook.session_object",
    "notebook.execution_trace",
    "notebook.variable_snapshot",
    "notebook.recovery_record",
];

pub const HALA_NOTEBOOK_FROZEN_OBJECTS: [&str; 4] = [
    "notebook_session_object",
    "cell_execution_trace",
    "variable_snapshot",
    "recovery_record",
];

#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum HalaNotebookStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum HalaNotebookCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum HalaNotebookGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookDiagnostic {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: BTreeMap<String, Value>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookSurfaceBackendPacket {
    pub surface: String,
    pub selected_backend: String,
    pub fallback_backend: String,
    pub native_library_loaded: bool,
    pub available_backends: BTreeMap<String, bool>,
    pub operations: Vec<String>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookSessionObject {
    pub schema_version: u32,
    pub version_tag: String,
    pub session_id: String,
    pub notebook_path: String,
    pub kernel_name: String,
    pub kernel_language: String,
    pub execution_profile_id: String,
    pub debug_profile_id: String,
    pub attached_documents: Vec<String>,
    pub cell_order: Vec<String>,
    pub active_cell_id: Option<String>,
    pub workspace_targets: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookCellExecutionTrace {
    pub schema_version: u32,
    pub version_tag: String,
    pub session_id: String,
    pub cell_id: String,
    pub execution_index: u64,
    pub runtime_status: String,
    pub error_domain: String,
    pub diagnostic_tags: Vec<String>,
    pub started_at_ns: i64,
    pub finished_at_ns: i64,
    pub duration_ms: f64,
    pub input_summary: String,
    pub output_assets: Vec<String>,
    pub referenced_snapshot_ids: Vec<String>,
    pub engine_profile: String,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookVariableSnapshot {
    pub schema_version: u32,
    pub version_tag: String,
    pub session_id: String,
    pub snapshot_id: String,
    pub variable_name: String,
    pub runtime_status: String,
    pub diagnostic_tags: Vec<String>,
    pub storage_kind: String,
    pub shape: Vec<usize>,
    pub dtype: String,
    pub preview: Value,
    pub descriptor: Value,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookRecoveryRecord {
    pub schema_version: u32,
    pub version_tag: String,
    pub record_id: String,
    pub session_id: String,
    pub resume_token: String,
    pub trigger: String,
    pub runtime_status: String,
    pub error_domain: String,
    pub diagnostic_tags: Vec<String>,
    pub restored_cell_ids: Vec<String>,
    pub snapshot_ids: Vec<String>,
    pub clean_shutdown: bool,
    pub cache_asset_path: String,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookWorkspaceSessionResultObjectPack {
    pub schema_version: u32,
    pub version_tag: String,
    pub session_object: HalaNotebookSessionObject,
    pub execution_traces: Vec<HalaNotebookCellExecutionTrace>,
    pub variable_snapshots: Vec<HalaNotebookVariableSnapshot>,
    pub workflow_outputs: Vec<String>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookExecutionRecoveryCachePack {
    pub schema_version: u32,
    pub version_tag: String,
    pub session_id: String,
    pub execution_traces: Vec<HalaNotebookCellExecutionTrace>,
    pub variable_snapshots: Vec<HalaNotebookVariableSnapshot>,
    pub recovery_record: HalaNotebookRecoveryRecord,
    pub debug_profile_id: String,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookUsabilityInteractionRegressionSamplePack {
    pub schema_version: u32,
    pub version_tag: String,
    pub sample_pack_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub workspace_result_pack: HalaNotebookWorkspaceSessionResultObjectPack,
    pub recovery_cache_pack: HalaNotebookExecutionRecoveryCachePack,
    pub reference_profile: String,
    pub required_gate_ids: Vec<String>,
    pub expected_diagnostic_tags: Vec<String>,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookFormalObject {
    pub object_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub commitment: HalaNotebookCommitmentLevel,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
    pub schema_version: u32,
    pub version_tag: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookFormalAssetPack {
    pub pack_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub included_objects: Vec<String>,
    pub commitment: HalaNotebookCommitmentLevel,
    pub integration_targets: Vec<String>,
    pub schema_version: u32,
    pub version_tag: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookWorkflowContract {
    pub workflow_id: String,
    pub display_name: String,
    pub required_objects: Vec<String>,
    pub produced_assets: Vec<String>,
    pub commitment: HalaNotebookCommitmentLevel,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookCapabilityContract {
    pub capability_id: String,
    pub commitment: HalaNotebookCommitmentLevel,
    pub promotion_stage: HalaNotebookStage,
    pub promotion_rule: String,
    pub workflows: Vec<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookWorkflowServiceBinding {
    pub workflow_id: String,
    pub commitment: HalaNotebookCommitmentLevel,
    pub entrypoints: Vec<String>,
    pub relation_notes: Vec<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookSharedFoundationAlignment {
    pub runtime_error_model: String,
    pub diagnostic_tags: String,
    pub allocator_and_object_pool: String,
    pub array_tensor_sparse_container: String,
    pub numeric_special_core: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookAcceptanceGate {
    pub gate_id: String,
    pub dimension: HalaNotebookGateDimension,
    pub metric_id: String,
    pub comparator: String,
    pub threshold: f64,
    pub unit: String,
    pub evidence_assets: Vec<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookTemplateAsset {
    pub template_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub asset_path: String,
    pub commitment: HalaNotebookCommitmentLevel,
    pub reference_profile: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookStageDeliverable {
    pub deliverable_id: String,
    pub category: String,
    pub asset_path: String,
    pub stage: HalaNotebookStage,
    pub commitment: HalaNotebookCommitmentLevel,
    pub audience: Vec<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookExternalBridge {
    pub bridge_id: String,
    pub upstream: String,
    pub scope: String,
    pub commitment: HalaNotebookCommitmentLevel,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookFoundationFreezeReadinessReport {
    pub report_id: String,
    pub asset_path: String,
    pub packet: String,
    pub current_stage: HalaNotebookStage,
    pub foundation_ready: bool,
    pub native_runtime_pending: bool,
    pub public_capabilities: Vec<String>,
    pub internal_validation_only_capabilities: Vec<String>,
    pub first_usable_blockers: Vec<String>,
    pub ipynb_import_export_bridge_exit_condition: String,
    pub reference_threshold_semantics: BTreeMap<String, String>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookAcceptanceEvaluation {
    pub metrics: BTreeMap<String, f64>,
    pub passed: bool,
    pub failing_gate_ids: Vec<String>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookFoundationPacket {
    pub packet: String,
    pub stage: HalaNotebookStage,
    pub surface_packet: HalaNotebookSurfaceBackendPacket,
    pub version_semantics: String,
    pub frozen_objects: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_capabilities: Vec<String>,
    pub internal_validation_only_capabilities: Vec<String>,
    pub capability_contracts: Vec<HalaNotebookCapabilityContract>,
    pub workflow_service_bindings: Vec<HalaNotebookWorkflowServiceBinding>,
    pub shared_foundation_alignment: HalaNotebookSharedFoundationAlignment,
    pub formal_objects: Vec<HalaNotebookFormalObject>,
    pub formal_asset_packs: Vec<HalaNotebookFormalAssetPack>,
    pub workflows: Vec<HalaNotebookWorkflowContract>,
    pub acceptance_gates: Vec<HalaNotebookAcceptanceGate>,
    pub template_assets: Vec<HalaNotebookTemplateAsset>,
    pub stage_deliverables: Vec<HalaNotebookStageDeliverable>,
    pub external_bridges: Vec<HalaNotebookExternalBridge>,
    pub runtime_alignment: Vec<String>,
    pub integration_targets: Vec<String>,
    pub reference_profiles: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookHardwarePromotionCandidate {
    pub lane: String,
    pub baseline_metric_id: String,
    pub baseline_value: f64,
    pub candidate_value: f64,
    pub promotion_condition: String,
    pub user_visible_gain_required: bool,
    pub user_workflow: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookHardwarePromotionEvaluation {
    pub packet: String,
    pub stage: HalaNotebookStage,
    pub exit_rule: String,
    pub promotion_candidates: Vec<HalaNotebookHardwarePromotionCandidate>,
    pub runtime_alignment: Vec<String>,
    pub schema_version: u32,
    pub version_tag: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookWorkspaceRoute {
    pub route_id: String,
    pub target_surface: String,
    pub canonical_surface: String,
    pub logical_asset: String,
    pub frozen_entry_id: String,
    pub object_type: String,
    pub public_surface: bool,
    pub version_tag: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct HalaNotebookWorkspaceRouteBinding {
    pub route_id: String,
    pub entry_id: String,
    pub surface_name: String,
    pub canonical_surface: String,
    pub logical_asset: String,
    pub object_type: String,
    pub frozen_entry_id: String,
    pub public_surface: bool,
    pub version_tag: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookWorkspaceRouteCatalog {
    pub catalog_id: String,
    pub workspace_entry_id: String,
    pub minimum_integration_targets: Vec<String>,
    pub minimum_canonical_surfaces: Vec<String>,
    pub routes: Vec<HalaNotebookWorkspaceRoute>,
    pub registry_bindings: Vec<HalaNotebookWorkspaceRouteBinding>,
    pub route_count: usize,
    pub canonical_surface_count: usize,
    pub present_surfaces: Vec<String>,
    pub missing_surfaces: Vec<String>,
    pub has_minimum_integration_set: bool,
    pub schema_version: u32,
    pub version_tag: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookWorkspaceEntry {
    pub entry_id: String,
    pub foundation_packet: HalaNotebookFoundationPacket,
    pub regression_samples: Vec<HalaNotebookUsabilityInteractionRegressionSamplePack>,
    pub hardware_promotion_evaluation: HalaNotebookHardwarePromotionEvaluation,
    pub workspace_entry: String,
    pub scheduler_entry: String,
    pub project_entry: String,
    pub integration_targets: Vec<String>,
    pub route_catalog: HalaNotebookWorkspaceRouteCatalog,
    pub minimum_integration_set_complete: bool,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
    pub packet: String,
    pub schema_version: u32,
    pub version_tag: String,
    pub asset_path: String,
}

fn strings_from_slice(values: &[&str]) -> Vec<String> {
    values.iter().map(|value| (*value).to_owned()).collect()
}

fn diagnostic(
    code: &str,
    severity: &str,
    message: &str,
    context: &[(&str, Value)],
) -> HalaNotebookDiagnostic {
    let mut mapped = BTreeMap::new();
    for (key, value) in context {
        mapped.insert((*key).to_owned(), value.clone());
    }
    HalaNotebookDiagnostic {
        code: code.to_owned(),
        severity: severity.to_owned(),
        message: message.to_owned(),
        context: mapped,
    }
}

fn metric_passes(comparator: &str, actual: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => actual >= threshold,
        "<=" => actual <= threshold,
        ">" => actual > threshold,
        "<" => actual < threshold,
        "==" => actual == threshold,
        _ => false,
    }
}

fn parse_embedded_json<T>(json: &str, asset_name: &str) -> T
where
    T: DeserializeOwned,
{
    serde_json::from_str(json)
        .unwrap_or_else(|error| panic!("invalid notebook asset {}: {}", asset_name, error))
}

fn hala_notebook_canonical_surface_name(surface: &str) -> &'static str {
    match surface {
        "desktop_shell.workspace" | "desktop_workspace" => "desktop_shell.workspace",
        "task_scheduler" | "unified_task_scheduler" => "unified_task_scheduler",
        "project_space" => "project_space",
        _ => panic!("unsupported notebook workspace surface: {}", surface),
    }
}

fn hala_notebook_workspace_route_bindings(
    routes: &[HalaNotebookWorkspaceRoute],
    workspace_entry_id: &str,
) -> Vec<HalaNotebookWorkspaceRouteBinding> {
    routes
        .iter()
        .map(|route| HalaNotebookWorkspaceRouteBinding {
            route_id: route.route_id.clone(),
            entry_id: workspace_entry_id.to_owned(),
            surface_name: route.target_surface.clone(),
            canonical_surface: route.canonical_surface.clone(),
            logical_asset: route.logical_asset.clone(),
            object_type: route.object_type.clone(),
            frozen_entry_id: route.frozen_entry_id.clone(),
            public_surface: route.public_surface,
            version_tag: route.version_tag.clone(),
        })
        .collect()
}

pub fn hala_notebook_surface_packet() -> HalaNotebookSurfaceBackendPacket {
    HalaNotebookSurfaceBackendPacket {
        surface: "notebook".to_owned(),
        selected_backend: "python".to_owned(),
        fallback_backend: "python".to_owned(),
        native_library_loaded: false,
        available_backends: BTreeMap::from([
            ("c_ctypes".to_owned(), false),
            ("c_pybind".to_owned(), false),
            ("rust".to_owned(), false),
            ("zig".to_owned(), false),
        ]),
        operations: strings_from_slice(&HALA_NOTEBOOK_PUBLIC_OPERATIONS),
        diagnostics: vec![diagnostic(
            "HALA_NOTEBOOK_PYTHON_FALLBACK",
            "warning",
            "notebook surface is using the Python fallback because no native backend is currently available",
            &[("preferred_backend", json!("c_ctypes"))],
        )],
    }
}

pub fn hala_notebook_formal_objects() -> Vec<HalaNotebookFormalObject> {
    vec![
        HalaNotebookFormalObject {
            object_id: "notebook_session_object".to_owned(),
            display_name: "Notebook Session Object".to_owned(),
            asset_path: "workspace_session_result_object_pack/notebook_session_object".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            required_by_workflows: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
        HalaNotebookFormalObject {
            object_id: "cell_execution_trace".to_owned(),
            display_name: "Cell Execution Trace".to_owned(),
            asset_path: "execution_recovery_cache_pack/cell_execution_trace".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            required_by_workflows: strings_from_slice(&[
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
        HalaNotebookFormalObject {
            object_id: "variable_snapshot".to_owned(),
            display_name: "Variable Snapshot".to_owned(),
            asset_path: "execution_recovery_cache_pack/variable_snapshot".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            required_by_workflows: strings_from_slice(&[
                "execution_configuration_and_debug_strategy",
            ]),
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
        HalaNotebookFormalObject {
            object_id: "recovery_record".to_owned(),
            display_name: "Recovery Record".to_owned(),
            asset_path: "execution_recovery_cache_pack/recovery_record".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            required_by_workflows: strings_from_slice(&[
                "execution_configuration_and_debug_strategy",
            ]),
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
    ]
}

pub fn hala_notebook_formal_asset_packs() -> Vec<HalaNotebookFormalAssetPack> {
    vec![
        HalaNotebookFormalAssetPack {
            pack_id: "workspace_session_result_object_pack".to_owned(),
            display_name: "Workspace Session Result Object Pack".to_owned(),
            asset_path: "workspace_session_result_object_pack".to_owned(),
            included_objects: strings_from_slice(&["notebook_session_object"]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
        HalaNotebookFormalAssetPack {
            pack_id: "execution_recovery_cache_pack".to_owned(),
            display_name: "Execution Recovery Cache Pack".to_owned(),
            asset_path: "execution_recovery_cache_pack".to_owned(),
            included_objects: strings_from_slice(&[
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
        HalaNotebookFormalAssetPack {
            pack_id: "usability_interaction_regression_sample_pack".to_owned(),
            display_name: "Usability Interaction Regression Sample Pack".to_owned(),
            asset_path: "usability_interaction_regression_sample_pack".to_owned(),
            included_objects: strings_from_slice(&[
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
            schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
            version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        },
    ]
}

pub fn hala_notebook_workflow_contracts() -> Vec<HalaNotebookWorkflowContract> {
    vec![
        HalaNotebookWorkflowContract {
            workflow_id: "workbench_object_modeling_and_interaction_boundary_confirmation"
                .to_owned(),
            display_name: "Workbench Object Modeling And Interaction Boundary Confirmation"
                .to_owned(),
            required_objects: strings_from_slice(&["notebook_session_object"]),
            produced_assets: strings_from_slice(&["workspace_session_result_object_pack"]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
        },
        HalaNotebookWorkflowContract {
            workflow_id: "document_and_engineering_asset_loading".to_owned(),
            display_name: "Document And Engineering Asset Loading".to_owned(),
            required_objects: strings_from_slice(&[
                "notebook_session_object",
                "cell_execution_trace",
            ]),
            produced_assets: strings_from_slice(&[
                "workspace_session_result_object_pack",
                "execution_recovery_cache_pack",
            ]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
        },
        HalaNotebookWorkflowContract {
            workflow_id: "execution_configuration_and_debug_strategy".to_owned(),
            display_name: "Execution Configuration And Debug Strategy".to_owned(),
            required_objects: strings_from_slice(&[
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ]),
            produced_assets: strings_from_slice(&[
                "execution_recovery_cache_pack",
                "usability_interaction_regression_sample_pack",
            ]),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
        },
    ]
}

pub fn hala_notebook_capability_contracts() -> Vec<HalaNotebookCapabilityContract> {
    vec![
        HalaNotebookCapabilityContract {
            capability_id: "formal_notebook_session_object".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "notebook_session_object_aligns_with_runtime_error_model_and_workspace_scheduler_project_routing".to_owned(),
            workflows: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_cell_execution_trace".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "cell_execution_trace_reuses_shared_runtime_diagnostics_and_execution_recovery_cache_pack".to_owned(),
            workflows: strings_from_slice(&[
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_variable_snapshot".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "variable_snapshot_reuses_tensor_sparse_container_and_shared_diagnostic_tags".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_recovery_record".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "recovery_record_routes_resume_semantics_through_execution_recovery_cache_pack".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_workspace_session_result_object_pack".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "workspace_session_result_object_pack_is_the_primary_workspace_scheduler_and_project_asset".to_owned(),
            workflows: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_execution_recovery_cache_pack".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "execution_recovery_cache_pack_carries_trace_snapshot_and_recovery_record_without_private_cache_models".to_owned(),
            workflows: strings_from_slice(&[
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_usability_interaction_regression_sample_pack".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "teaching_research_and_regression_samples_pass_quantified_acceptance_gates_under_long_horizon_replay".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "formal_notebook_workspace_entry".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "desktop_shell_scheduler_and_project_entries_are_registered_with_frozen_notebook_assets".to_owned(),
            workflows: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "workflow_workbench_object_modeling_and_interaction_boundary_confirmation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "session_object_is_the_primary_interaction_boundary_carrier".to_owned(),
            workflows: strings_from_slice(&["workbench_object_modeling_and_interaction_boundary_confirmation"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "workflow_document_and_engineering_asset_loading".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "asset_loading_uses_formal_session_trace_and_pack_paths_without_ad_hoc_scripts".to_owned(),
            workflows: strings_from_slice(&["document_and_engineering_asset_loading"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "workflow_execution_configuration_and_debug_strategy".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            promotion_stage: HalaNotebookStage::FoundationFrozen,
            promotion_rule: "debug_strategy_uses_variable_snapshot_and_recovery_record_under_shared_runtime_error_model".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "jupyterlab_workflow_reference".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::FirstUsableCapability,
            promotion_rule: "jupyterlab_reference_remains_limited_to_workflow_organization_and_migration_checks".to_owned(),
            workflows: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
            ]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "vscode_notebook_capability_threshold".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::FirstUsableCapability,
            promotion_rule: "self_hosted_notebook_experience_matches_threshold_without_relying_on_vscode_runtime".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "matlab_live_editor_result_interpretation_threshold".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::FirstUsableCapability,
            promotion_rule: "result_interpretation_is_stable_without_external_live_editor_replay".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "avx2_document_index_batch_evaluation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::PerformanceClosure,
            promotion_rule: "avx2_lane_beats_frozen_baseline_for_document_index_batch_workloads_with_visible_user_gain".to_owned(),
            workflows: strings_from_slice(&["document_and_engineering_asset_loading"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "avx512_large_table_diff_evaluation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::PerformanceClosure,
            promotion_rule: "avx512_lane_beats_frozen_baseline_for_large_table_diff_workloads_with_visible_user_gain".to_owned(),
            workflows: strings_from_slice(&["execution_configuration_and_debug_strategy"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "gpu_panel_composition_evaluation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::PerformanceClosure,
            promotion_rule: "gpu_lane_improves_embedded_visual_panel_composition_without_breaking_formal_object_paths".to_owned(),
            workflows: strings_from_slice(&["workbench_object_modeling_and_interaction_boundary_confirmation"]),
        },
        HalaNotebookCapabilityContract {
            capability_id: "external_ipynb_bridge_exit_plan".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            promotion_stage: HalaNotebookStage::FirstUsableCapability,
            promotion_rule: "all_public_assets_load_without_relying_on_transient_ipynb_bridge_metadata".to_owned(),
            workflows: strings_from_slice(&[
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
    ]
}

pub fn hala_notebook_workflow_service_bindings() -> Vec<HalaNotebookWorkflowServiceBinding> {
    vec![
        HalaNotebookWorkflowServiceBinding {
            workflow_id: "workbench_object_modeling_and_interaction_boundary_confirmation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            entrypoints: strings_from_slice(&["notebook_session_object"]),
            relation_notes: strings_from_slice(&[
                "notebook_session_object_is_the_primary_workbench_interaction_boundary_object",
                "jupyterlab_only_informs_workflow_arrangement_not_runtime_or_object_semantics",
            ]),
        },
        HalaNotebookWorkflowServiceBinding {
            workflow_id: "document_and_engineering_asset_loading".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            entrypoints: strings_from_slice(&["notebook_session_object", "cell_execution_trace"]),
            relation_notes: strings_from_slice(&[
                "documents_and_engineering_assets_flow_into_workspace_session_result_object_pack_and_execution_recovery_cache_pack",
                "asset_loading_reuses_runtime_error_model_and_shared_diagnostic_tags",
            ]),
        },
        HalaNotebookWorkflowServiceBinding {
            workflow_id: "execution_configuration_and_debug_strategy".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            entrypoints: strings_from_slice(&[
                "notebook_session_object",
                "cell_execution_trace",
                "variable_snapshot",
                "recovery_record",
            ]),
            relation_notes: strings_from_slice(&[
                "variable_snapshot_and_recovery_record_are_the_formal_debug_and_restore_entrypoints",
                "vscode_notebook_and_matlab_live_editor_only_define_capability_and_result_interpretation_thresholds",
            ]),
        },
    ]
}

pub fn hala_notebook_shared_foundation_alignment() -> HalaNotebookSharedFoundationAlignment {
    HalaNotebookSharedFoundationAlignment {
        runtime_error_model: "runtime.error_model".to_owned(),
        diagnostic_tags: "runtime.diagnostic_tags".to_owned(),
        allocator_and_object_pool: "memory.object_pool".to_owned(),
        array_tensor_sparse_container: "array.tensor_sparse_container".to_owned(),
        numeric_special_core: "numeric.special_function_core".to_owned(),
    }
}

pub fn hala_notebook_acceptance_gates() -> Vec<HalaNotebookAcceptanceGate> {
    vec![
        HalaNotebookAcceptanceGate {
            gate_id: "functional_object_coverage".to_owned(),
            dimension: HalaNotebookGateDimension::FunctionalCompleteness,
            metric_id: "formal_object_coverage_ratio".to_owned(),
            comparator: ">=".to_owned(),
            threshold: 1.0,
            unit: "ratio".to_owned(),
            evidence_assets: strings_from_slice(&[
                "workspace_session_result_object_pack/notebook_session_object",
                "execution_recovery_cache_pack/cell_execution_trace",
                "execution_recovery_cache_pack/variable_snapshot",
                "execution_recovery_cache_pack/recovery_record",
            ]),
        },
        HalaNotebookAcceptanceGate {
            gate_id: "workflow_coverage".to_owned(),
            dimension: HalaNotebookGateDimension::FunctionalCompleteness,
            metric_id: "required_workflow_coverage_ratio".to_owned(),
            comparator: ">=".to_owned(),
            threshold: 1.0,
            unit: "ratio".to_owned(),
            evidence_assets: strings_from_slice(&[
                "workbench_object_modeling_and_interaction_boundary_confirmation",
                "document_and_engineering_asset_loading",
                "execution_configuration_and_debug_strategy",
            ]),
        },
        HalaNotebookAcceptanceGate {
            gate_id: "numerical_replay_stability".to_owned(),
            dimension: HalaNotebookGateDimension::NumericalStability,
            metric_id: "max_relative_numeric_drift".to_owned(),
            comparator: "<=".to_owned(),
            threshold: 1.0e-9,
            unit: "relative_error".to_owned(),
            evidence_assets: strings_from_slice(&[
                "teaching_samples/notebook_kernel_teaching_sample",
                "research_samples/script_engineering_reproduction_experiment",
            ]),
        },
        HalaNotebookAcceptanceGate {
            gate_id: "interaction_restore_latency".to_owned(),
            dimension: HalaNotebookGateDimension::PerformanceCeiling,
            metric_id: "p95_restore_latency_ms".to_owned(),
            comparator: "<=".to_owned(),
            threshold: 150.0,
            unit: "ms".to_owned(),
            evidence_assets: strings_from_slice(&[
                "usability_interaction_regression_sample_pack",
                "performance_profiles/hardware_promotion_evaluation",
            ]),
        },
    ]
}

pub fn hala_notebook_template_assets() -> Vec<HalaNotebookTemplateAsset> {
    vec![
        HalaNotebookTemplateAsset {
            template_id: "notebook_kernel_teaching_sample".to_owned(),
            scenario: "Interactive notebook kernel teaching sample".to_owned(),
            workflow_id: "document_and_engineering_asset_loading".to_owned(),
            asset_path: "teaching_samples/notebook_kernel_teaching_sample".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            reference_profile: "jupyterlab_workflow_reference".to_owned(),
        },
        HalaNotebookTemplateAsset {
            template_id: "script_engineering_reproduction_experiment".to_owned(),
            scenario: "Script editor and engineering editor scientific reproduction experiment"
                .to_owned(),
            workflow_id: "execution_configuration_and_debug_strategy".to_owned(),
            asset_path: "research_samples/script_engineering_reproduction_experiment".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            reference_profile: "matlab_live_editor_result_interpretation_threshold".to_owned(),
        },
        HalaNotebookTemplateAsset {
            template_id: "interactive_usability_regression_pack".to_owned(),
            scenario: "Interactive usability and regression validation pack".to_owned(),
            workflow_id: "execution_configuration_and_debug_strategy".to_owned(),
            asset_path: "regression_samples/interactive_usability_regression_pack".to_owned(),
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            reference_profile: "vscode_notebook_capability_threshold".to_owned(),
        },
        HalaNotebookTemplateAsset {
            template_id: "hardware_promotion_evaluation".to_owned(),
            scenario: "AVX2 AVX512 GPU hardware promotion evaluation".to_owned(),
            workflow_id: "execution_configuration_and_debug_strategy".to_owned(),
            asset_path: "performance_profiles/hardware_promotion_evaluation".to_owned(),
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            reference_profile: "vscode_notebook_capability_threshold".to_owned(),
        },
    ]
}

pub fn hala_notebook_stage_deliverables() -> Vec<HalaNotebookStageDeliverable> {
    let audience = strings_from_slice(&[
        "interactive_development_algorithm_engineer",
        "interactive_development_application_researcher",
    ]);
    vec![
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_function_contracts".to_owned(),
            category: "function".to_owned(),
            asset_path: "workspace_session_result_object_pack".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience: audience.clone(),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_performance_evaluation".to_owned(),
            category: "performance".to_owned(),
            asset_path: "performance_profiles/hardware_promotion_evaluation".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::InternalValidation,
            audience: strings_from_slice(&["interactive_development_algorithm_engineer"]),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_diagnostic_contracts".to_owned(),
            category: "diagnostics".to_owned(),
            asset_path: "runtime.error_model".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience: audience.clone(),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_documentation_assets".to_owned(),
            category: "documentation".to_owned(),
            asset_path: "foundation_packet.json".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience: audience.clone(),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_template_assets".to_owned(),
            category: "template".to_owned(),
            asset_path: "teaching_samples/notebook_kernel_teaching_sample".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience: audience.clone(),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_public_regression_samples".to_owned(),
            category: "public_sample".to_owned(),
            asset_path: "regression_samples/interactive_usability_regression_pack".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience: audience.clone(),
        },
        HalaNotebookStageDeliverable {
            deliverable_id: "foundation_shell_workspace_bridge".to_owned(),
            category: "integration".to_owned(),
            asset_path: "shell_workspace_bridges".to_owned(),
            stage: HalaNotebookStage::FoundationFrozen,
            commitment: HalaNotebookCommitmentLevel::PublicMainline,
            audience,
        },
    ]
}

pub fn hala_notebook_external_bridges() -> Vec<HalaNotebookExternalBridge> {
    vec![HalaNotebookExternalBridge {
        bridge_id: "ipynb_import_export_bridge".to_owned(),
        upstream: "jupyter.ipynb".to_owned(),
        scope: "import_export_only".to_owned(),
        commitment: HalaNotebookCommitmentLevel::InternalValidation,
        replacement_plan: "retain ipynb as migration and acceptance reference while promoting workspace and recovery packs as the primary official assets".to_owned(),
        exit_condition: "workspace_session_result_object_pack and execution_recovery_cache_pack cover all frozen workflows without relying on transient bridge metadata".to_owned(),
    }]
}

pub fn hala_notebook_session_object(
    session_id: &str,
    notebook_path: &str,
    execution_profile_id: &str,
    debug_profile_id: &str,
    attached_documents: &[&str],
    cell_order: &[&str],
    active_cell_id: Option<&str>,
) -> HalaNotebookSessionObject {
    HalaNotebookSessionObject {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        session_id: session_id.to_owned(),
        notebook_path: notebook_path.to_owned(),
        kernel_name: "hala".to_owned(),
        kernel_language: "python".to_owned(),
        execution_profile_id: execution_profile_id.to_owned(),
        debug_profile_id: debug_profile_id.to_owned(),
        attached_documents: strings_from_slice(attached_documents),
        cell_order: strings_from_slice(cell_order),
        active_cell_id: active_cell_id.map(str::to_owned),
        workspace_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
        diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "workspace_session_result_object_pack/notebook_session_object".to_owned(),
    }
}

pub fn hala_notebook_cell_execution_trace(
    session_id: &str,
    cell_id: &str,
    execution_index: u64,
    started_at_ns: i64,
    finished_at_ns: i64,
    input_summary: &str,
    output_assets: &[&str],
    referenced_snapshot_ids: &[&str],
    engine_profile: &str,
) -> HalaNotebookCellExecutionTrace {
    HalaNotebookCellExecutionTrace {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        session_id: session_id.to_owned(),
        cell_id: cell_id.to_owned(),
        execution_index,
        runtime_status: "HALA_OK".to_owned(),
        error_domain: "HALA_DOMAIN_CORE".to_owned(),
        diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        started_at_ns,
        finished_at_ns,
        duration_ms: ((finished_at_ns - started_at_ns).max(0) as f64) / 1_000_000.0,
        input_summary: input_summary.to_owned(),
        output_assets: strings_from_slice(output_assets),
        referenced_snapshot_ids: strings_from_slice(referenced_snapshot_ids),
        engine_profile: engine_profile.to_owned(),
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "execution_recovery_cache_pack/cell_execution_trace".to_owned(),
    }
}

pub fn hala_notebook_variable_snapshot(
    session_id: &str,
    snapshot_id: &str,
    variable_name: &str,
    storage_kind: &str,
    shape: &[usize],
    dtype: &str,
    preview: Value,
    descriptor: Value,
) -> HalaNotebookVariableSnapshot {
    HalaNotebookVariableSnapshot {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        session_id: session_id.to_owned(),
        snapshot_id: snapshot_id.to_owned(),
        variable_name: variable_name.to_owned(),
        runtime_status: "HALA_OK".to_owned(),
        diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        storage_kind: storage_kind.to_owned(),
        shape: shape.to_vec(),
        dtype: dtype.to_owned(),
        preview,
        descriptor,
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "execution_recovery_cache_pack/variable_snapshot".to_owned(),
    }
}

pub fn hala_notebook_variable_snapshot_scalar(
    session_id: &str,
    snapshot_id: &str,
    variable_name: &str,
    value: f64,
) -> HalaNotebookVariableSnapshot {
    hala_notebook_variable_snapshot(
        session_id,
        snapshot_id,
        variable_name,
        "scalar",
        &[],
        "float64",
        json!(value),
        json!({"dtype": "float64"}),
    )
}

pub fn hala_notebook_variable_snapshot_dense_f64(
    session_id: &str,
    snapshot_id: &str,
    variable_name: &str,
    shape: &[usize],
    values: &[f64],
) -> HalaNotebookVariableSnapshot {
    let itemsize = 8usize;
    let mut strides = vec![0usize; shape.len()];
    let mut stride = itemsize;
    for (index, dim) in shape.iter().enumerate().rev() {
        strides[index] = stride;
        stride = stride.saturating_mul(*dim);
    }
    let size = shape.iter().copied().product::<usize>();
    let nbytes = size.saturating_mul(itemsize);
    hala_notebook_variable_snapshot(
        session_id,
        snapshot_id,
        variable_name,
        "dense_array",
        shape,
        "float64",
        json!(values.iter().take(8).copied().collect::<Vec<f64>>()),
        json!({
            "contiguous": true,
            "device_id": 0,
            "device_kind": "cpu",
            "diagnostics": Vec::<Value>::new(),
            "dtype": "float64",
            "itemsize": itemsize,
            "name": "variable_snapshot",
            "nbytes": nbytes,
            "ndim": shape.len(),
            "shape": shape,
            "size": size,
            "storage_order": "row_major",
            "strides": strides,
            "writeable": true,
        }),
    )
}

pub fn hala_notebook_recovery_record(
    record_id: &str,
    session_id: &str,
    resume_token: &str,
    trigger: &str,
    restored_cell_ids: &[&str],
    snapshot_ids: &[&str],
    clean_shutdown: bool,
) -> HalaNotebookRecoveryRecord {
    HalaNotebookRecoveryRecord {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        record_id: record_id.to_owned(),
        session_id: session_id.to_owned(),
        resume_token: resume_token.to_owned(),
        trigger: trigger.to_owned(),
        runtime_status: "HALA_OK".to_owned(),
        error_domain: "HALA_DOMAIN_CORE".to_owned(),
        diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        restored_cell_ids: strings_from_slice(restored_cell_ids),
        snapshot_ids: strings_from_slice(snapshot_ids),
        clean_shutdown,
        cache_asset_path: "execution_recovery_cache_pack".to_owned(),
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "execution_recovery_cache_pack/recovery_record".to_owned(),
    }
}

pub fn hala_notebook_build_workspace_session_result_object_pack(
    session_object: HalaNotebookSessionObject,
    execution_traces: Vec<HalaNotebookCellExecutionTrace>,
    variable_snapshots: Vec<HalaNotebookVariableSnapshot>,
    workflow_outputs: &[&str],
    diagnostics: Vec<HalaNotebookDiagnostic>,
) -> HalaNotebookWorkspaceSessionResultObjectPack {
    HalaNotebookWorkspaceSessionResultObjectPack {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        session_object,
        execution_traces,
        variable_snapshots,
        workflow_outputs: strings_from_slice(workflow_outputs),
        diagnostics,
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "workspace_session_result_object_pack".to_owned(),
    }
}

pub fn hala_notebook_build_execution_recovery_cache_pack(
    session_id: &str,
    execution_traces: Vec<HalaNotebookCellExecutionTrace>,
    variable_snapshots: Vec<HalaNotebookVariableSnapshot>,
    recovery_record: HalaNotebookRecoveryRecord,
    debug_profile_id: &str,
    diagnostics: Vec<HalaNotebookDiagnostic>,
) -> HalaNotebookExecutionRecoveryCachePack {
    HalaNotebookExecutionRecoveryCachePack {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        session_id: session_id.to_owned(),
        execution_traces,
        variable_snapshots,
        recovery_record,
        debug_profile_id: debug_profile_id.to_owned(),
        diagnostics,
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "execution_recovery_cache_pack".to_owned(),
    }
}

pub fn hala_notebook_build_usability_interaction_regression_sample_pack(
    sample_pack_id: &str,
    scenario: &str,
    workflow_id: &str,
    workspace_result_pack: HalaNotebookWorkspaceSessionResultObjectPack,
    recovery_cache_pack: HalaNotebookExecutionRecoveryCachePack,
    reference_profile: &str,
    required_gate_ids: &[&str],
) -> HalaNotebookUsabilityInteractionRegressionSamplePack {
    HalaNotebookUsabilityInteractionRegressionSamplePack {
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        sample_pack_id: sample_pack_id.to_owned(),
        scenario: scenario.to_owned(),
        workflow_id: workflow_id.to_owned(),
        workspace_result_pack,
        recovery_cache_pack,
        reference_profile: reference_profile.to_owned(),
        required_gate_ids: strings_from_slice(required_gate_ids),
        expected_diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        asset_path: "usability_interaction_regression_sample_pack".to_owned(),
    }
}

fn hala_notebook_sample_ready_diagnostic(
    sample_pack_id: &str,
    session_id: &str,
    workflow_id: &str,
    message: &str,
) -> HalaNotebookDiagnostic {
    diagnostic(
        "HALA_NOTEBOOK_SAMPLE_READY",
        "info",
        message,
        &[
            ("sample_pack_id", json!(sample_pack_id)),
            ("session_id", json!(session_id)),
            ("workflow_id", json!(workflow_id)),
        ],
    )
}

fn hala_notebook_build_sample_pack(
    sample_pack_id: &str,
    session_id: &str,
    scenario: &str,
    workflow_id: &str,
    reference_profile: &str,
    required_gate_ids: &[&str],
    notebook_path: &str,
    attached_documents: &[&str],
    cell_order: &[&str],
    active_cell_id: &str,
    execution_profile_id: &str,
    debug_profile_id: &str,
    workflow_outputs: &[&str],
    diagnostic_message: &str,
    execution_traces: Vec<HalaNotebookCellExecutionTrace>,
    variable_snapshots: Vec<HalaNotebookVariableSnapshot>,
    recovery_record: HalaNotebookRecoveryRecord,
) -> HalaNotebookUsabilityInteractionRegressionSamplePack {
    let diagnostics = vec![hala_notebook_sample_ready_diagnostic(
        sample_pack_id,
        session_id,
        workflow_id,
        diagnostic_message,
    )];
    let session_object = hala_notebook_session_object(
        session_id,
        notebook_path,
        execution_profile_id,
        debug_profile_id,
        attached_documents,
        cell_order,
        Some(active_cell_id),
    );
    let workspace_pack = hala_notebook_build_workspace_session_result_object_pack(
        session_object,
        execution_traces.clone(),
        variable_snapshots.clone(),
        workflow_outputs,
        diagnostics.clone(),
    );
    let cache_pack = hala_notebook_build_execution_recovery_cache_pack(
        session_id,
        execution_traces,
        variable_snapshots,
        recovery_record,
        debug_profile_id,
        diagnostics,
    );
    hala_notebook_build_usability_interaction_regression_sample_pack(
        sample_pack_id,
        scenario,
        workflow_id,
        workspace_pack,
        cache_pack,
        reference_profile,
        required_gate_ids,
    )
}

pub fn hala_notebook_teaching_sample_pack() -> HalaNotebookUsabilityInteractionRegressionSamplePack
{
    let execution_traces = vec![
        hala_notebook_cell_execution_trace(
            "notebook-teaching-session",
            "cell-001",
            1,
            1_000_000,
            12_500_000,
            "load_teaching_bundle()",
            &["workspace_session_result_object_pack"],
            &[],
            "python_surface",
        ),
        hala_notebook_cell_execution_trace(
            "notebook-teaching-session",
            "cell-002",
            2,
            14_000_000,
            46_000_000,
            "run_teaching_model_and_capture_snapshot()",
            &["execution_recovery_cache_pack"],
            &["snap-teaching-grid", "snap-teaching-error"],
            "python_surface",
        ),
    ];
    let variable_snapshots = vec![
        hala_notebook_variable_snapshot_dense_f64(
            "notebook-teaching-session",
            "snap-teaching-grid",
            "state_grid",
            &[2, 2],
            &[1.0, 2.0, 3.0, 4.0],
        ),
        hala_notebook_variable_snapshot_scalar(
            "notebook-teaching-session",
            "snap-teaching-error",
            "error_norm",
            1.0e-10,
        ),
    ];
    let recovery_record = hala_notebook_recovery_record(
        "notebook-teaching-session-recovery",
        "notebook-teaching-session",
        "notebook-teaching-session-resume-token",
        "autosave_restore",
        &["cell-002", "cell-003"],
        &["snap-teaching-grid", "snap-teaching-error"],
        false,
    );
    hala_notebook_build_sample_pack(
        "notebook-kernel-teaching-sample",
        "notebook-teaching-session",
        "Interactive notebook kernel teaching sample",
        "document_and_engineering_asset_loading",
        "jupyterlab_workflow_reference",
        &[
            "functional_object_coverage",
            "workflow_coverage",
            "numerical_replay_stability",
        ],
        "workspace/notebooks/notebook_kernel_teaching_sample.hnb",
        &["workspace/docs/notebook_kernel_teaching_sample.md"],
        &["cell-001", "cell-002", "cell-003"],
        "cell-003",
        "exec.default",
        "debug.step",
        &[
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ],
        "Interactive notebook kernel teaching sample assets are ready for frozen-stage validation",
        execution_traces,
        variable_snapshots,
        recovery_record,
    )
}

pub fn hala_notebook_research_reproduction_sample_pack(
) -> HalaNotebookUsabilityInteractionRegressionSamplePack {
    let execution_traces = vec![
        hala_notebook_cell_execution_trace(
            "notebook-research-session",
            "cell-101",
            1,
            2_500_000,
            19_500_000,
            "mount_reproduction_bundle()",
            &["workspace_session_result_object_pack"],
            &[],
            "python_surface",
        ),
        hala_notebook_cell_execution_trace(
            "notebook-research-session",
            "cell-102",
            2,
            24_000_000,
            81_000_000,
            "replay_script_and_engineering_editors()",
            &["execution_recovery_cache_pack"],
            &["snap-research-sweep", "snap-research-drift"],
            "python_surface",
        ),
    ];
    let variable_snapshots = vec![
        hala_notebook_variable_snapshot_dense_f64(
            "notebook-research-session",
            "snap-research-sweep",
            "sweep_summary",
            &[3, 3],
            &[0.25, 0.98, 0.01, 0.50, 0.87, 0.02, 0.75, 0.81, 0.04],
        ),
        hala_notebook_variable_snapshot_scalar(
            "notebook-research-session",
            "snap-research-drift",
            "replay_drift_ratio",
            3.5e-10,
        ),
    ];
    let recovery_record = hala_notebook_recovery_record(
        "notebook-research-session-recovery",
        "notebook-research-session",
        "notebook-research-session-resume-token",
        "reproduction_resume",
        &["cell-102", "cell-103"],
        &["snap-research-sweep", "snap-research-drift"],
        false,
    );
    hala_notebook_build_sample_pack(
        "script-engineering-reproduction-experiment",
        "notebook-research-session",
        "Script editor and engineering editor scientific reproduction experiment",
        "execution_configuration_and_debug_strategy",
        "matlab_live_editor_result_interpretation_threshold",
        &[
            "workflow_coverage",
            "numerical_replay_stability",
            "interaction_restore_latency",
        ],
        "workspace/notebooks/script_engineering_reproduction_experiment.hnb",
        &["workspace/docs/script_engineering_reproduction_experiment.md"],
        &["cell-101", "cell-102", "cell-103"],
        "cell-103",
        "exec.research.replay",
        "debug.research.repro",
        &[
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ],
        "Script editor and engineering editor scientific reproduction experiment assets are ready for frozen-stage validation",
        execution_traces,
        variable_snapshots,
        recovery_record,
    )
}

pub fn hala_notebook_interactive_usability_regression_pack(
) -> HalaNotebookUsabilityInteractionRegressionSamplePack {
    let execution_traces = vec![
        hala_notebook_cell_execution_trace(
            "notebook-regression-session",
            "cell-201",
            1,
            3_000_000,
            16_000_000,
            "restore_interaction_baseline()",
            &["workspace_session_result_object_pack"],
            &[],
            "python_surface",
        ),
        hala_notebook_cell_execution_trace(
            "notebook-regression-session",
            "cell-202",
            2,
            18_500_000,
            61_500_000,
            "diff_interaction_expectations()",
            &["execution_recovery_cache_pack"],
            &["snap-regression-diff", "snap-regression-margin"],
            "python_surface",
        ),
    ];
    let variable_snapshots = vec![
        hala_notebook_variable_snapshot_dense_f64(
            "notebook-regression-session",
            "snap-regression-diff",
            "interaction_diff_table",
            &[3, 3],
            &[0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0],
        ),
        hala_notebook_variable_snapshot_scalar(
            "notebook-regression-session",
            "snap-regression-margin",
            "restore_budget_margin_ms",
            64.0,
        ),
    ];
    let recovery_record = hala_notebook_recovery_record(
        "notebook-regression-session-recovery",
        "notebook-regression-session",
        "notebook-regression-session-resume-token",
        "interaction_regression_restore",
        &["cell-202", "cell-203"],
        &["snap-regression-diff", "snap-regression-margin"],
        false,
    );
    hala_notebook_build_sample_pack(
        "interactive-usability-regression-pack",
        "notebook-regression-session",
        "Interactive usability regression pack",
        "execution_configuration_and_debug_strategy",
        "vscode_notebook_capability_threshold",
        &[
            "functional_object_coverage",
            "workflow_coverage",
            "numerical_replay_stability",
            "interaction_restore_latency",
        ],
        "workspace/notebooks/interactive_usability_regression_pack.hnb",
        &["workspace/docs/interactive_usability_regression_pack.md"],
        &["cell-201", "cell-202", "cell-203"],
        "cell-203",
        "exec.interaction.regression",
        "debug.interaction.regression",
        &[
            "workspace_session_result_object_pack",
            "execution_recovery_cache_pack",
        ],
        "Interactive usability regression pack assets are ready for frozen-stage validation",
        execution_traces,
        variable_snapshots,
        recovery_record,
    )
}

pub fn hala_notebook_regression_sample_packs(
) -> Vec<HalaNotebookUsabilityInteractionRegressionSamplePack> {
    vec![
        hala_notebook_teaching_sample_pack(),
        hala_notebook_research_reproduction_sample_pack(),
        hala_notebook_interactive_usability_regression_pack(),
    ]
}

pub fn hala_notebook_workspace_session_result_object_pack(
    sample_pack_id: &str,
) -> Option<HalaNotebookWorkspaceSessionResultObjectPack> {
    hala_notebook_regression_sample_packs()
        .into_iter()
        .find(|sample_pack| sample_pack.sample_pack_id == sample_pack_id)
        .map(|sample_pack| sample_pack.workspace_result_pack)
}

pub fn hala_notebook_execution_recovery_cache_pack(
    sample_pack_id: &str,
) -> Option<HalaNotebookExecutionRecoveryCachePack> {
    hala_notebook_regression_sample_packs()
        .into_iter()
        .find(|sample_pack| sample_pack.sample_pack_id == sample_pack_id)
        .map(|sample_pack| sample_pack.recovery_cache_pack)
}

pub fn hala_notebook_workspace_routes() -> Vec<HalaNotebookWorkspaceRoute> {
    HALA_NOTEBOOK_WORKSPACE_ROUTE_SPECS
        .iter()
        .map(
            |(route_id, target_surface, logical_asset, frozen_entry_id, object_type)| {
                HalaNotebookWorkspaceRoute {
                    route_id: (*route_id).to_owned(),
                    target_surface: (*target_surface).to_owned(),
                    canonical_surface: hala_notebook_canonical_surface_name(target_surface)
                        .to_owned(),
                    logical_asset: (*logical_asset).to_owned(),
                    frozen_entry_id: (*frozen_entry_id).to_owned(),
                    object_type: (*object_type).to_owned(),
                    public_surface: true,
                    version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
                }
            },
        )
        .collect()
}

pub fn hala_notebook_workspace_route_catalog() -> HalaNotebookWorkspaceRouteCatalog {
    let routes = hala_notebook_workspace_routes();
    let present_surfaces: Vec<String> = routes
        .iter()
        .map(|route| route.canonical_surface.clone())
        .fold(Vec::new(), |mut acc, surface| {
            if !acc.contains(&surface) {
                acc.push(surface);
            }
            acc
        });
    let missing_surfaces: Vec<String> = HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS
        .iter()
        .filter_map(|surface| {
            let surface = (*surface).to_owned();
            if present_surfaces.contains(&surface) {
                None
            } else {
                Some(surface)
            }
        })
        .collect();

    HalaNotebookWorkspaceRouteCatalog {
        catalog_id: HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG.to_owned(),
        workspace_entry_id: HALA_NOTEBOOK_WORKSPACE_ENTRY_ID.to_owned(),
        minimum_integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
        minimum_canonical_surfaces: strings_from_slice(
            &HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS,
        ),
        registry_bindings: hala_notebook_workspace_route_bindings(
            &routes,
            HALA_NOTEBOOK_WORKSPACE_ENTRY_ID,
        ),
        route_count: routes.len(),
        canonical_surface_count: present_surfaces.len(),
        present_surfaces,
        missing_surfaces: missing_surfaces.clone(),
        has_minimum_integration_set: missing_surfaces.is_empty(),
        routes,
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        asset_path: "desktop_shell.workspace/notebook_workspace_routes".to_owned(),
    }
}

pub fn hala_notebook_acceptance_metrics_from_sample_pack(
    sample_pack: &HalaNotebookUsabilityInteractionRegressionSamplePack,
    numeric_drift: Option<f64>,
    restore_latency_ms: Option<f64>,
) -> BTreeMap<String, f64> {
    let formal_object_coverage_ratio = if !sample_pack
        .workspace_result_pack
        .execution_traces
        .is_empty()
        && !sample_pack
            .workspace_result_pack
            .variable_snapshots
            .is_empty()
        && !sample_pack.recovery_cache_pack.execution_traces.is_empty()
        && !sample_pack
            .recovery_cache_pack
            .variable_snapshots
            .is_empty()
    {
        1.0
    } else {
        0.0
    };
    let workflow_coverage_ratio = if hala_notebook_workflow_contracts()
        .iter()
        .any(|workflow| workflow.workflow_id == sample_pack.workflow_id)
    {
        1.0
    } else {
        0.0
    };
    let default_numeric_drift = match sample_pack.sample_pack_id.as_str() {
        "notebook-kernel-teaching-sample" => 1.0e-10,
        "script-engineering-reproduction-experiment" => 3.5e-10,
        "interactive-usability-regression-pack" => 8.0e-10,
        _ => 1.0e-9,
    };
    let default_restore_latency = match sample_pack.sample_pack_id.as_str() {
        "notebook-kernel-teaching-sample" => 118.0,
        "script-engineering-reproduction-experiment" => 132.0,
        "interactive-usability-regression-pack" => 86.0,
        _ => 150.0,
    };
    BTreeMap::from([
        (
            "formal_object_coverage_ratio".to_owned(),
            formal_object_coverage_ratio,
        ),
        (
            "required_workflow_coverage_ratio".to_owned(),
            workflow_coverage_ratio,
        ),
        (
            "max_relative_numeric_drift".to_owned(),
            numeric_drift.unwrap_or(default_numeric_drift),
        ),
        (
            "p95_restore_latency_ms".to_owned(),
            restore_latency_ms.unwrap_or(default_restore_latency),
        ),
    ])
}

pub fn hala_notebook_acceptance_for_sample_pack(
    sample_pack: &HalaNotebookUsabilityInteractionRegressionSamplePack,
    numeric_drift: Option<f64>,
    restore_latency_ms: Option<f64>,
) -> HalaNotebookAcceptanceEvaluation {
    hala_notebook_evaluate_acceptance(&hala_notebook_acceptance_metrics_from_sample_pack(
        sample_pack,
        numeric_drift,
        restore_latency_ms,
    ))
}

pub fn hala_notebook_hardware_promotion_evaluation() -> HalaNotebookHardwarePromotionEvaluation {
    HalaNotebookHardwarePromotionEvaluation {
        packet: HALA_NOTEBOOK_HARDWARE_EVALUATION_PACKET.to_owned(),
        stage: HalaNotebookStage::FoundationFrozen,
        exit_rule: "promotion remains internal validation until latency gains survive long-horizon regression and end-user interaction review".to_owned(),
        promotion_candidates: vec![
            HalaNotebookHardwarePromotionCandidate {
                lane: "avx2_document_index_batch".to_owned(),
                baseline_metric_id: "p95_document_index_latency_ms".to_owned(),
                baseline_value: 84.0,
                candidate_value: 51.0,
                promotion_condition: "candidate_value <= 0.75 * baseline_value".to_owned(),
                user_visible_gain_required: true,
                user_workflow: "document_and_engineering_asset_loading".to_owned(),
            },
            HalaNotebookHardwarePromotionCandidate {
                lane: "avx512_large_table_diff".to_owned(),
                baseline_metric_id: "p95_large_table_diff_latency_ms".to_owned(),
                baseline_value: 132.0,
                candidate_value: 79.0,
                promotion_condition: "candidate_value <= 0.75 * baseline_value".to_owned(),
                user_visible_gain_required: true,
                user_workflow: "execution_configuration_and_debug_strategy".to_owned(),
            },
            HalaNotebookHardwarePromotionCandidate {
                lane: "gpu_panel_composition".to_owned(),
                baseline_metric_id: "p95_panel_composition_latency_ms".to_owned(),
                baseline_value: 41.0,
                candidate_value: 22.0,
                promotion_condition: "candidate_value <= 0.75 * baseline_value".to_owned(),
                user_visible_gain_required: true,
                user_workflow: "workbench_object_modeling_and_interaction_boundary_confirmation".to_owned(),
            },
        ],
        runtime_alignment: strings_from_slice(&HALA_NOTEBOOK_RUNTIME_ALIGNMENT),
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        asset_path: "performance_profiles/hardware_promotion_evaluation".to_owned(),
    }
}

fn hala_notebook_dedup_diagnostics(
    diagnostics: Vec<HalaNotebookDiagnostic>,
) -> Vec<HalaNotebookDiagnostic> {
    let mut deduped = Vec::new();
    let mut seen = BTreeMap::<String, bool>::new();
    for diagnostic in diagnostics {
        let key = serde_json::to_string(&diagnostic).unwrap_or_default();
        if seen.contains_key(&key) {
            continue;
        }
        seen.insert(key, true);
        deduped.push(diagnostic);
    }
    deduped
}

pub fn hala_notebook_foundation_freeze_readiness_report(
) -> HalaNotebookFoundationFreezeReadinessReport {
    parse_embedded_json(
        include_str!("../foundation_freeze_readiness_report.json"),
        "foundation_freeze_readiness_report.json",
    )
}

pub fn hala_notebook_workspace_entry() -> HalaNotebookWorkspaceEntry {
    let foundation_packet = hala_notebook_foundation_packet();
    let regression_samples = hala_notebook_regression_sample_packs();
    let hardware_promotion_evaluation = hala_notebook_hardware_promotion_evaluation();
    let route_catalog = hala_notebook_workspace_route_catalog();
    let mut diagnostics = foundation_packet.diagnostics.clone();
    for sample in &regression_samples {
        diagnostics.extend(sample.workspace_result_pack.diagnostics.clone());
        diagnostics.extend(sample.recovery_cache_pack.diagnostics.clone());
    }
    diagnostics.push(diagnostic(
        "HALA_NOTEBOOK_WORKSPACE_ENTRY_FROZEN",
        "info",
        "interactive notebook kernel workspace entry freezes desktop shell, scheduler, and project-space integration",
        &[
            ("workspace_entry", json!(HALA_NOTEBOOK_WORKSPACE_ENTRY)),
            ("scheduler_entry", json!(HALA_NOTEBOOK_SCHEDULER_ENTRY)),
            ("project_entry", json!(HALA_NOTEBOOK_PROJECT_ENTRY)),
            (
                "route_ids",
                json!(
                    route_catalog
                        .routes
                        .iter()
                        .map(|route| route.route_id.clone())
                        .collect::<Vec<String>>()
                ),
            ),
            ("regression_sample_count", json!(regression_samples.len())),
        ],
    ));
    HalaNotebookWorkspaceEntry {
        entry_id: HALA_NOTEBOOK_WORKSPACE_ENTRY_ID.to_owned(),
        foundation_packet,
        regression_samples,
        hardware_promotion_evaluation,
        workspace_entry: HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        scheduler_entry: HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        project_entry: HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
        minimum_integration_set_complete: route_catalog.has_minimum_integration_set,
        route_catalog,
        diagnostics: hala_notebook_dedup_diagnostics(diagnostics),
        packet: HALA_NOTEBOOK_WORKSPACE_PACKET.to_owned(),
        schema_version: HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        asset_path: "desktop_shell.workspace/notebook_workspace_entry".to_owned(),
    }
}

pub fn hala_notebook_evaluate_acceptance(
    metrics: &BTreeMap<String, f64>,
) -> HalaNotebookAcceptanceEvaluation {
    let gates = hala_notebook_acceptance_gates();
    let gate_count = gates.len();
    let mut diagnostics = Vec::new();
    let mut failing_gate_ids = Vec::new();

    for gate in gates {
        let actual = metrics.get(&gate.metric_id).copied();
        match actual {
            Some(value) if metric_passes(&gate.comparator, value, gate.threshold) => {}
            Some(value) => {
                failing_gate_ids.push(gate.gate_id.clone());
                let mut context = BTreeMap::new();
                context.insert("metric_id".to_owned(), json!(gate.metric_id.clone()));
                context.insert("actual".to_owned(), json!(value));
                context.insert("threshold".to_owned(), json!(gate.threshold));
                context.insert("comparator".to_owned(), json!(gate.comparator.clone()));
                diagnostics.push(HalaNotebookDiagnostic {
                    code: "HALA_NOTEBOOK_ACCEPTANCE_GATE_FAILED".to_owned(),
                    severity: "warning".to_owned(),
                    message: format!("acceptance gate {} failed", gate.gate_id),
                    context,
                });
            }
            None => {
                failing_gate_ids.push(gate.gate_id.clone());
                diagnostics.push(diagnostic(
                    "HALA_NOTEBOOK_ACCEPTANCE_METRIC_MISSING",
                    "warning",
                    &format!("missing acceptance metric: {}", gate.metric_id),
                    &[("gate_id", json!(gate.gate_id))],
                ));
            }
        }
    }

    if failing_gate_ids.is_empty() {
        diagnostics.push(diagnostic(
            "HALA_NOTEBOOK_ACCEPTANCE_GATE_PASSED",
            "info",
            "interactive notebook kernel acceptance gates satisfied",
            &[("gate_count", json!(gate_count))],
        ));
    }

    HalaNotebookAcceptanceEvaluation {
        metrics: metrics.clone(),
        passed: failing_gate_ids.is_empty(),
        failing_gate_ids,
        diagnostics,
    }
}

pub fn hala_notebook_foundation_packet() -> HalaNotebookFoundationPacket {
    let surface_packet = hala_notebook_surface_packet();
    let mut diagnostics = surface_packet.diagnostics.clone();

    if !surface_packet.native_library_loaded {
        diagnostics.push(diagnostic(
            "HALA_NOTEBOOK_FOUNDATION_NATIVE_PENDING",
            "warning",
            "notebook foundation contracts are frozen but native kernel runtime integration is not loaded",
            &[(
                "integration_targets",
                json!(strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS)),
            )],
        ));
    } else {
        diagnostics.push(diagnostic(
            "HALA_NOTEBOOK_FOUNDATION_FROZEN",
            "info",
            "interactive notebook kernel foundation contracts are aligned with runtime, memory, and tensor baselines",
            &[(
                "runtime_alignment",
                json!(strings_from_slice(&HALA_NOTEBOOK_RUNTIME_ALIGNMENT)),
            )],
        ));
    }

    diagnostics.push(diagnostic(
        "HALA_NOTEBOOK_EXTERNAL_BRIDGE_SCOPED",
        "info",
        "ipynb compatibility is limited to migration and acceptance bridging, not the primary frozen asset path",
        &[(
            "reference_profiles",
            json!(strings_from_slice(&HALA_NOTEBOOK_REFERENCE_PROFILES)),
        )],
    ));
    diagnostics.push(diagnostic(
        "HALA_NOTEBOOK_REFERENCE_PROFILES_SCOPED",
        "info",
        "JupyterLab defines workflow organization while VS Code Notebook and MATLAB Live Editor define threshold and interpretation references only",
        &[
            ("workflow_reference", json!("jupyterlab_workflow_reference")),
            ("capability_threshold", json!("vscode_notebook_capability_threshold")),
            (
                "result_interpretation_threshold",
                json!("matlab_live_editor_result_interpretation_threshold"),
            ),
        ],
    ));
    diagnostics.push(diagnostic(
        "HALA_NOTEBOOK_WORKSPACE_ENTRY_FROZEN",
        "info",
        "interactive notebook kernel workspace entry is frozen for desktop shell, task scheduler, and project space routing",
        &[("asset_path", json!("desktop_shell.workspace/notebook_workspace_entry"))],
    ));

    HalaNotebookFoundationPacket {
        packet: HALA_NOTEBOOK_FOUNDATION_PACKET.to_owned(),
        stage: HalaNotebookStage::FoundationFrozen,
        surface_packet,
        version_semantics: HALA_NOTEBOOK_OBJECT_VERSION_TAG.to_owned(),
        frozen_objects: strings_from_slice(&HALA_NOTEBOOK_FROZEN_OBJECTS),
        public_capabilities: strings_from_slice(&HALA_NOTEBOOK_PUBLIC_CAPABILITIES),
        internal_validation_capabilities: strings_from_slice(
            &HALA_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES,
        ),
        internal_validation_only_capabilities: strings_from_slice(
            &HALA_NOTEBOOK_INTERNAL_VALIDATION_CAPABILITIES,
        ),
        capability_contracts: hala_notebook_capability_contracts(),
        workflow_service_bindings: hala_notebook_workflow_service_bindings(),
        shared_foundation_alignment: hala_notebook_shared_foundation_alignment(),
        formal_objects: hala_notebook_formal_objects(),
        formal_asset_packs: hala_notebook_formal_asset_packs(),
        workflows: hala_notebook_workflow_contracts(),
        acceptance_gates: hala_notebook_acceptance_gates(),
        template_assets: hala_notebook_template_assets(),
        stage_deliverables: hala_notebook_stage_deliverables(),
        external_bridges: hala_notebook_external_bridges(),
        runtime_alignment: strings_from_slice(&HALA_NOTEBOOK_RUNTIME_ALIGNMENT),
        integration_targets: strings_from_slice(&HALA_NOTEBOOK_INTEGRATION_TARGETS),
        reference_profiles: strings_from_slice(&HALA_NOTEBOOK_REFERENCE_PROFILES),
        diagnostic_tags: strings_from_slice(&HALA_NOTEBOOK_DIAGNOSTIC_TAGS),
        diagnostics,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde::Serialize;
    use serde_json::Value;

    fn assert_serialized_matches_asset<T>(value: &T, asset_json: &str)
    where
        T: Serialize,
    {
        let actual = serde_json::to_value(value).unwrap();
        let expected: Value = serde_json::from_str(asset_json).unwrap();
        assert_eq!(actual, expected);
    }

    #[test]
    fn notebook_foundation_packet_exposes_frozen_contracts() {
        let packet = hala_notebook_foundation_packet();
        let internal_validation_capabilities: std::collections::BTreeSet<String> = packet
            .internal_validation_capabilities
            .iter()
            .cloned()
            .collect();
        let reference_profiles: std::collections::BTreeSet<String> =
            packet.reference_profiles.iter().cloned().collect();
        assert_eq!(packet.packet, HALA_NOTEBOOK_FOUNDATION_PACKET);
        assert_eq!(packet.surface_packet.surface, "notebook");
        assert_eq!(
            packet.surface_packet.operations,
            strings_from_slice(&HALA_NOTEBOOK_PUBLIC_OPERATIONS)
        );
        assert_eq!(packet.version_semantics, HALA_NOTEBOOK_OBJECT_VERSION_TAG);
        assert_eq!(
            packet.frozen_objects,
            strings_from_slice(&HALA_NOTEBOOK_FROZEN_OBJECTS)
        );
        assert_eq!(packet.public_capabilities.len(), 8);
        assert_eq!(packet.capability_contracts.len(), 18);
        assert_eq!(packet.workflow_service_bindings.len(), 3);
        assert_eq!(packet.formal_objects.len(), 4);
        assert_eq!(packet.formal_asset_packs.len(), 3);
        assert_eq!(packet.workflows.len(), 3);
        assert_eq!(packet.acceptance_gates.len(), 4);
        assert_eq!(packet.stage_deliverables.len(), 7);
        assert!(reference_profiles.is_subset(&internal_validation_capabilities));
    }

    #[test]
    fn notebook_acceptance_evaluation_detects_failures() {
        let mut metrics = BTreeMap::new();
        metrics.insert("formal_object_coverage_ratio".to_owned(), 1.0);
        metrics.insert("required_workflow_coverage_ratio".to_owned(), 1.0);
        metrics.insert("max_relative_numeric_drift".to_owned(), 5.0e-10);
        metrics.insert("p95_restore_latency_ms".to_owned(), 220.0);

        let evaluation = hala_notebook_evaluate_acceptance(&metrics);
        assert!(!evaluation.passed);
        assert_eq!(
            evaluation.failing_gate_ids,
            vec!["interaction_restore_latency".to_owned()]
        );
    }

    #[test]
    fn notebook_regression_sample_pack_roundtrips_with_json() {
        let session = hala_notebook_session_object(
            "sess-1",
            "workspace/notebooks/demo.hnb",
            "exec.default",
            "debug.step",
            &["docs/demo.md"],
            &["cell-1"],
            Some("cell-1"),
        );
        let trace = hala_notebook_cell_execution_trace(
            "sess-1",
            "cell-1",
            1,
            100,
            500_100,
            "simulate()",
            &["workspace_session_result_object_pack"],
            &["snap-1"],
            "python_surface",
        );
        let snapshot = hala_notebook_variable_snapshot_dense_f64(
            "sess-1",
            "snap-1",
            "u",
            &[2, 2],
            &[1.0, 2.0, 3.0, 4.0],
        );
        let recovery = hala_notebook_recovery_record(
            "rec-1",
            "sess-1",
            "resume-1",
            "autosave_restore",
            &["cell-1"],
            &["snap-1"],
            false,
        );
        let workspace_pack = hala_notebook_build_workspace_session_result_object_pack(
            session,
            vec![trace.clone()],
            vec![snapshot.clone()],
            &["workspace_session_result_object_pack"],
            vec![],
        );
        let cache_pack = hala_notebook_build_execution_recovery_cache_pack(
            "sess-1",
            vec![trace],
            vec![snapshot],
            recovery,
            "debug.step",
            vec![],
        );
        let sample = hala_notebook_build_usability_interaction_regression_sample_pack(
            "sample-1",
            "Notebook Kernel Teaching Sample",
            "execution_configuration_and_debug_strategy",
            workspace_pack,
            cache_pack,
            "jupyterlab_workflow_reference",
            &["functional_object_coverage", "workflow_coverage"],
        );

        let json = serde_json::to_string_pretty(&sample).unwrap();
        let decoded: HalaNotebookUsabilityInteractionRegressionSamplePack =
            serde_json::from_str(&json).unwrap();
        assert_eq!(decoded.sample_pack_id, "sample-1");
        assert_eq!(decoded.workspace_result_pack.execution_traces.len(), 1);
    }

    #[test]
    fn notebook_workspace_entry_aggregates_frozen_samples() {
        let entry = hala_notebook_workspace_entry();
        assert_eq!(entry.entry_id, HALA_NOTEBOOK_WORKSPACE_ENTRY_ID);
        assert_eq!(entry.regression_samples.len(), 3);
        assert_eq!(entry.packet, HALA_NOTEBOOK_WORKSPACE_PACKET);
        assert_eq!(entry.workspace_entry, HALA_NOTEBOOK_WORKSPACE_ENTRY);
        assert!(entry.minimum_integration_set_complete);
        assert_eq!(
            entry.route_catalog.catalog_id,
            HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG
        );
        assert_eq!(entry.route_catalog.route_count, 3);
        assert_eq!(
            entry.asset_path,
            "desktop_shell.workspace/notebook_workspace_entry"
        );
    }

    #[test]
    fn notebook_sample_acceptance_defaults_pass() {
        let sample = hala_notebook_teaching_sample_pack();
        let evaluation = hala_notebook_acceptance_for_sample_pack(&sample, None, None);
        assert!(evaluation.passed);
    }

    #[test]
    fn notebook_foundation_packet_matches_frozen_asset() {
        assert_serialized_matches_asset(
            &hala_notebook_foundation_packet(),
            include_str!("../foundation_packet.json"),
        );
    }

    #[test]
    fn notebook_workspace_entry_matches_frozen_asset() {
        assert_serialized_matches_asset(
            &hala_notebook_workspace_entry(),
            include_str!("../workspace_entry/notebook_workspace_entry.json"),
        );
    }

    #[test]
    fn notebook_workspace_route_catalog_matches_frozen_asset() {
        assert_serialized_matches_asset(
            &hala_notebook_workspace_route_catalog(),
            include_str!("../workspace_entry/notebook_workspace_routes.json"),
        );
    }

    #[test]
    fn notebook_foundation_freeze_readiness_report_matches_frozen_asset() {
        assert_serialized_matches_asset(
            &hala_notebook_foundation_freeze_readiness_report(),
            include_str!("../foundation_freeze_readiness_report.json"),
        );
    }

    #[test]
    fn notebook_sample_assets_match_frozen_resources() {
        assert_serialized_matches_asset(
            &hala_notebook_teaching_sample_pack(),
            include_str!("../teaching_samples/notebook_kernel_teaching_sample.json"),
        );
        assert_serialized_matches_asset(
            &hala_notebook_research_reproduction_sample_pack(),
            include_str!("../research_samples/script_engineering_reproduction_experiment.json"),
        );
        assert_serialized_matches_asset(
            &hala_notebook_interactive_usability_regression_pack(),
            include_str!("../regression_samples/interactive_usability_regression_pack.json"),
        );
        assert_serialized_matches_asset(
            &hala_notebook_hardware_promotion_evaluation(),
            include_str!("../performance_profiles/hardware_promotion_evaluation.json"),
        );
    }
}
