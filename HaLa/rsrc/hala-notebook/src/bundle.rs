use crate::foundation::{
    hala_notebook_acceptance_for_sample_pack, hala_notebook_acceptance_gates,
    hala_notebook_research_reproduction_sample_pack, hala_notebook_teaching_sample_pack,
    hala_notebook_workflow_contracts, HalaNotebookAcceptanceEvaluation, HalaNotebookAcceptanceGate,
    HalaNotebookCellExecutionTrace, HalaNotebookDiagnostic, HalaNotebookExecutionRecoveryCachePack,
    HalaNotebookExternalBridge, HalaNotebookFormalAssetPack, HalaNotebookFormalObject,
    HalaNotebookFoundationFreezeReadinessReport, HalaNotebookFoundationPacket,
    HalaNotebookHardwarePromotionEvaluation, HalaNotebookRecoveryRecord, HalaNotebookSessionObject,
    HalaNotebookStageDeliverable, HalaNotebookTemplateAsset,
    HalaNotebookUsabilityInteractionRegressionSamplePack, HalaNotebookVariableSnapshot,
    HalaNotebookWorkflowContract, HalaNotebookWorkspaceEntry, HalaNotebookWorkspaceRouteCatalog,
    HalaNotebookWorkspaceSessionResultObjectPack, HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS,
    HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION, HALA_NOTEBOOK_OBJECT_VERSION_TAG,
    HALA_NOTEBOOK_PROJECT_ENTRY, HALA_NOTEBOOK_SCHEDULER_ENTRY, HALA_NOTEBOOK_WORKSPACE_ENTRY,
};
#[cfg(test)]
use crate::foundation::{
    hala_notebook_execution_recovery_cache_pack, hala_notebook_foundation_freeze_readiness_report,
    hala_notebook_foundation_packet, hala_notebook_hardware_promotion_evaluation,
    hala_notebook_workspace_entry, hala_notebook_workspace_route_catalog,
    hala_notebook_workspace_session_result_object_pack,
};
use serde::{de::DeserializeOwned, Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET: &str = "P1-NOTEBOOK-BUNDLE-013";
pub const HALA_NOTEBOOK_SHELL_BRIDGE_PACKET: &str = "P1-NOTEBOOK-SHELL-BRIDGE-013";

const HALA_NOTEBOOK_RUNTIME_STATUS_ALLOWLIST: [&str; 1] = ["HALA_OK"];
const HALA_NOTEBOOK_RUNTIME_STATUS_PREFIXES: [&str; 2] = ["HALA_ERR_", "HALA_STATUS_"];
const HALA_NOTEBOOK_ERROR_DOMAIN_PREFIX: &str = "HALA_DOMAIN_";
const HALA_NOTEBOOK_PRIVATE_RUNTIME_PREFIXES: [&str; 2] = ["NOTEBOOK_", "HALA_NOTEBOOK_"];
const HALA_NOTEBOOK_PRIVATE_ERROR_DOMAIN_PREFIXES: [&str; 2] =
    ["NOTEBOOK_", "HALA_DOMAIN_NOTEBOOK"];

const HALA_NOTEBOOK_ASSET_MANIFEST_JSON: &str = include_str!("../asset_manifest.json");
const HALA_NOTEBOOK_FOUNDATION_PACKET_JSON: &str = include_str!("../foundation_packet.json");
const HALA_NOTEBOOK_FOUNDATION_BUNDLE_JSON: &str = include_str!("../foundation_bundle.json");
const HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_JSON: &str =
    include_str!("../foundation_freeze_readiness_report.json");
const HALA_NOTEBOOK_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/notebook_workspace_entry.json");
const HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_JSON: &str =
    include_str!("../workspace_entry/notebook_workspace_routes.json");
const HALA_NOTEBOOK_TEACHING_SAMPLE_JSON: &str =
    include_str!("../teaching_samples/notebook_kernel_teaching_sample.json");
const HALA_NOTEBOOK_RESEARCH_SAMPLE_JSON: &str =
    include_str!("../research_samples/script_engineering_reproduction_experiment.json");
const HALA_NOTEBOOK_REGRESSION_SAMPLE_JSON: &str =
    include_str!("../regression_samples/interactive_usability_regression_pack.json");
const HALA_NOTEBOOK_HARDWARE_EVALUATION_JSON: &str =
    include_str!("../performance_profiles/hardware_promotion_evaluation.json");
const HALA_NOTEBOOK_TEACHING_WORKSPACE_RESULT_PACK_JSON: &str =
    include_str!("../workspace_session_result_packs/notebook-kernel-teaching-sample.json");
const HALA_NOTEBOOK_RESEARCH_WORKSPACE_RESULT_PACK_JSON: &str = include_str!(
    "../workspace_session_result_packs/script-engineering-reproduction-experiment.json"
);
const HALA_NOTEBOOK_REGRESSION_WORKSPACE_RESULT_PACK_JSON: &str =
    include_str!("../workspace_session_result_packs/interactive-usability-regression-pack.json");
const HALA_NOTEBOOK_TEACHING_RECOVERY_CACHE_PACK_JSON: &str =
    include_str!("../execution_recovery_cache_packs/notebook-kernel-teaching-sample.json");
const HALA_NOTEBOOK_RESEARCH_RECOVERY_CACHE_PACK_JSON: &str = include_str!(
    "../execution_recovery_cache_packs/script-engineering-reproduction-experiment.json"
);
const HALA_NOTEBOOK_REGRESSION_RECOVERY_CACHE_PACK_JSON: &str =
    include_str!("../execution_recovery_cache_packs/interactive-usability-regression-pack.json");
const HALA_NOTEBOOK_TEACHING_WORKSPACE_BUNDLE_JSON: &str =
    include_str!("../workspace_bundles/notebook-kernel-teaching-sample.json");
const HALA_NOTEBOOK_RESEARCH_WORKSPACE_BUNDLE_JSON: &str =
    include_str!("../workspace_bundles/script-engineering-reproduction-experiment.json");
const HALA_NOTEBOOK_REGRESSION_WORKSPACE_BUNDLE_JSON: &str =
    include_str!("../workspace_bundles/interactive-usability-regression-pack.json");
const HALA_NOTEBOOK_TEACHING_SHELL_BRIDGE_JSON: &str =
    include_str!("../shell_workspace_bridges/notebook-kernel-teaching-sample.json");
const HALA_NOTEBOOK_RESEARCH_SHELL_BRIDGE_JSON: &str =
    include_str!("../shell_workspace_bridges/script-engineering-reproduction-experiment.json");
const HALA_NOTEBOOK_REGRESSION_SHELL_BRIDGE_JSON: &str =
    include_str!("../shell_workspace_bridges/interactive-usability-regression-pack.json");
const HALA_NOTEBOOK_TEACHING_REFERENCE_IPYNB_JSON: &str =
    include_str!("../reference_ipynb/notebook_kernel_teaching_sample.ipynb");
const HALA_NOTEBOOK_RESEARCH_REFERENCE_IPYNB_JSON: &str =
    include_str!("../reference_ipynb/script_engineering_reproduction_experiment.ipynb");
const HALA_NOTEBOOK_REGRESSION_REFERENCE_IPYNB_JSON: &str =
    include_str!("../reference_ipynb/interactive_usability_regression_pack.ipynb");

const HALA_NOTEBOOK_RESOURCE_ASSETS: [(&str, &str, &str); 27] = [
    (
        "asset_manifest",
        "asset_manifest.json",
        HALA_NOTEBOOK_ASSET_MANIFEST_JSON,
    ),
    (
        "foundation_packet",
        "foundation_packet.json",
        HALA_NOTEBOOK_FOUNDATION_PACKET_JSON,
    ),
    (
        "foundation_bundle",
        "foundation_bundle.json",
        HALA_NOTEBOOK_FOUNDATION_BUNDLE_JSON,
    ),
    (
        "foundation_freeze_readiness_report",
        "foundation_freeze_readiness_report.json",
        HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_JSON,
    ),
    (
        "workspace_entry",
        "workspace_entry/notebook_workspace_entry.json",
        HALA_NOTEBOOK_WORKSPACE_ENTRY_JSON,
    ),
    (
        "workspace_route_catalog",
        "workspace_entry/notebook_workspace_routes.json",
        HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_JSON,
    ),
    (
        "desktop_shell.workspace/notebook_workspace_entry",
        "workspace_entry/notebook_workspace_entry.json",
        HALA_NOTEBOOK_WORKSPACE_ENTRY_JSON,
    ),
    (
        "desktop_shell.workspace/notebook_workspace_routes",
        "workspace_entry/notebook_workspace_routes.json",
        HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_JSON,
    ),
    (
        "notebook_kernel_teaching_sample",
        "teaching_samples/notebook_kernel_teaching_sample.json",
        HALA_NOTEBOOK_TEACHING_SAMPLE_JSON,
    ),
    (
        "script_engineering_reproduction_experiment",
        "research_samples/script_engineering_reproduction_experiment.json",
        HALA_NOTEBOOK_RESEARCH_SAMPLE_JSON,
    ),
    (
        "interactive_usability_regression_pack",
        "regression_samples/interactive_usability_regression_pack.json",
        HALA_NOTEBOOK_REGRESSION_SAMPLE_JSON,
    ),
    (
        "hardware_promotion_evaluation",
        "performance_profiles/hardware_promotion_evaluation.json",
        HALA_NOTEBOOK_HARDWARE_EVALUATION_JSON,
    ),
    (
        "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        "workspace_session_result_packs/notebook-kernel-teaching-sample.json",
        HALA_NOTEBOOK_TEACHING_WORKSPACE_RESULT_PACK_JSON,
    ),
    (
        "workspace_session_result_object_pack:script-engineering-reproduction-experiment",
        "workspace_session_result_packs/script-engineering-reproduction-experiment.json",
        HALA_NOTEBOOK_RESEARCH_WORKSPACE_RESULT_PACK_JSON,
    ),
    (
        "workspace_session_result_object_pack:interactive-usability-regression-pack",
        "workspace_session_result_packs/interactive-usability-regression-pack.json",
        HALA_NOTEBOOK_REGRESSION_WORKSPACE_RESULT_PACK_JSON,
    ),
    (
        "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
        "execution_recovery_cache_packs/notebook-kernel-teaching-sample.json",
        HALA_NOTEBOOK_TEACHING_RECOVERY_CACHE_PACK_JSON,
    ),
    (
        "execution_recovery_cache_pack:script-engineering-reproduction-experiment",
        "execution_recovery_cache_packs/script-engineering-reproduction-experiment.json",
        HALA_NOTEBOOK_RESEARCH_RECOVERY_CACHE_PACK_JSON,
    ),
    (
        "execution_recovery_cache_pack:interactive-usability-regression-pack",
        "execution_recovery_cache_packs/interactive-usability-regression-pack.json",
        HALA_NOTEBOOK_REGRESSION_RECOVERY_CACHE_PACK_JSON,
    ),
    (
        "workspace_bundle:notebook-kernel-teaching-sample",
        "workspace_bundles/notebook-kernel-teaching-sample.json",
        HALA_NOTEBOOK_TEACHING_WORKSPACE_BUNDLE_JSON,
    ),
    (
        "workspace_bundle:script-engineering-reproduction-experiment",
        "workspace_bundles/script-engineering-reproduction-experiment.json",
        HALA_NOTEBOOK_RESEARCH_WORKSPACE_BUNDLE_JSON,
    ),
    (
        "workspace_bundle:interactive-usability-regression-pack",
        "workspace_bundles/interactive-usability-regression-pack.json",
        HALA_NOTEBOOK_REGRESSION_WORKSPACE_BUNDLE_JSON,
    ),
    (
        "shell_workspace_bridge:notebook-kernel-teaching-sample",
        "shell_workspace_bridges/notebook-kernel-teaching-sample.json",
        HALA_NOTEBOOK_TEACHING_SHELL_BRIDGE_JSON,
    ),
    (
        "shell_workspace_bridge:script-engineering-reproduction-experiment",
        "shell_workspace_bridges/script-engineering-reproduction-experiment.json",
        HALA_NOTEBOOK_RESEARCH_SHELL_BRIDGE_JSON,
    ),
    (
        "shell_workspace_bridge:interactive-usability-regression-pack",
        "shell_workspace_bridges/interactive-usability-regression-pack.json",
        HALA_NOTEBOOK_REGRESSION_SHELL_BRIDGE_JSON,
    ),
    (
        "reference_ipynb:notebook-kernel-teaching-sample",
        "reference_ipynb/notebook_kernel_teaching_sample.ipynb",
        HALA_NOTEBOOK_TEACHING_REFERENCE_IPYNB_JSON,
    ),
    (
        "reference_ipynb:script-engineering-reproduction-experiment",
        "reference_ipynb/script_engineering_reproduction_experiment.ipynb",
        HALA_NOTEBOOK_RESEARCH_REFERENCE_IPYNB_JSON,
    ),
    (
        "reference_ipynb:interactive-usability-regression-pack",
        "reference_ipynb/interactive_usability_regression_pack.ipynb",
        HALA_NOTEBOOK_REGRESSION_REFERENCE_IPYNB_JSON,
    ),
];

const HALA_NOTEBOOK_REQUIRED_STAGE_DELIVERABLE_CATEGORIES: [&str; 7] = [
    "function",
    "performance",
    "diagnostics",
    "documentation",
    "template",
    "public_sample",
    "integration",
];

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookValidationReport {
    pub validation_id: String,
    pub valid: bool,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookShellWorkspaceBridge {
    pub packet: String,
    pub sample_pack_id: String,
    pub session_id: String,
    pub workspace_session_payload: BTreeMap<String, Value>,
    pub active_context_payload: BTreeMap<String, Value>,
    pub layout_payload: BTreeMap<String, Value>,
    pub result_dock_payload: BTreeMap<String, Value>,
    pub crash_recovery_snapshot_payload: BTreeMap<String, Value>,
    pub diagnostics: Vec<HalaNotebookDiagnostic>,
    pub schema_version: u32,
    pub version_tag: String,
    pub asset_path: String,
    #[serde(default)]
    pub workspace_session_json: String,
    #[serde(default)]
    pub active_context_json: String,
    #[serde(default)]
    pub layout_state_json: String,
    #[serde(default)]
    pub result_dock_json: String,
    #[serde(default)]
    pub crash_recovery_snapshot_json: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookFoundationBundle {
    pub packet: String,
    pub foundation_packet: HalaNotebookFoundationPacket,
    pub workspace_entry: HalaNotebookWorkspaceEntry,
    pub foundation_freeze_readiness_report: HalaNotebookFoundationFreezeReadinessReport,
    pub asset_manifest: BTreeMap<String, String>,
    pub formal_objects: Vec<HalaNotebookFormalObject>,
    pub formal_asset_packs: Vec<HalaNotebookFormalAssetPack>,
    pub workflow_contracts: Vec<HalaNotebookWorkflowContract>,
    pub acceptance_gates: Vec<HalaNotebookAcceptanceGate>,
    pub template_assets: Vec<HalaNotebookTemplateAsset>,
    pub stage_deliverables: Vec<HalaNotebookStageDeliverable>,
    pub external_bridges: Vec<HalaNotebookExternalBridge>,
    pub hardware_promotion_evaluation: HalaNotebookHardwarePromotionEvaluation,
    pub regression_samples: Vec<HalaNotebookUsabilityInteractionRegressionSamplePack>,
    pub sample_acceptance: BTreeMap<String, HalaNotebookAcceptanceEvaluation>,
    pub shell_workspace_bridges: Vec<HalaNotebookShellWorkspaceBridge>,
    pub validation: HalaNotebookValidationReport,
    pub schema_version: u32,
    pub version_tag: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct HalaNotebookWorkspaceBundle {
    pub workspace_entry: HalaNotebookWorkspaceEntry,
    pub foundation_packet: HalaNotebookFoundationPacket,
    pub workspace_route_catalog: HalaNotebookWorkspaceRouteCatalog,
    pub asset_manifest: BTreeMap<String, String>,
    pub formal_objects: Vec<HalaNotebookFormalObject>,
    pub formal_asset_packs: Vec<HalaNotebookFormalAssetPack>,
    pub workflow_contracts: Vec<HalaNotebookWorkflowContract>,
    pub acceptance_gates: Vec<HalaNotebookAcceptanceGate>,
    pub template_assets: Vec<HalaNotebookTemplateAsset>,
    pub stage_deliverables: Vec<HalaNotebookStageDeliverable>,
    pub external_bridges: Vec<HalaNotebookExternalBridge>,
    pub hardware_promotion_evaluation: HalaNotebookHardwarePromotionEvaluation,
    pub sample_validation: HalaNotebookValidationReport,
    pub sample_acceptance: HalaNotebookAcceptanceEvaluation,
    pub shell_workspace_bridge: HalaNotebookShellWorkspaceBridge,
    pub workspace_bundle: HalaNotebookUsabilityInteractionRegressionSamplePack,
}

#[derive(Clone, Debug, PartialEq)]
pub enum HalaNotebookFormalAsset {
    AssetManifest(BTreeMap<String, String>),
    ReferenceNotebook(Value),
    FoundationPacket(HalaNotebookFoundationPacket),
    FoundationBundle(HalaNotebookFoundationBundle),
    FoundationFreezeReadinessReport(HalaNotebookFoundationFreezeReadinessReport),
    WorkspaceEntry(HalaNotebookWorkspaceEntry),
    WorkspaceRouteCatalog(HalaNotebookWorkspaceRouteCatalog),
    SamplePack(HalaNotebookUsabilityInteractionRegressionSamplePack),
    HardwarePromotionEvaluation(HalaNotebookHardwarePromotionEvaluation),
    WorkspaceSessionResultObjectPack(HalaNotebookWorkspaceSessionResultObjectPack),
    ExecutionRecoveryCachePack(HalaNotebookExecutionRecoveryCachePack),
    NotebookSessionObject(HalaNotebookSessionObject),
    CellExecutionTrace(HalaNotebookCellExecutionTrace),
    VariableSnapshot(HalaNotebookVariableSnapshot),
    RecoveryRecord(HalaNotebookRecoveryRecord),
    ShellWorkspaceBridge(HalaNotebookShellWorkspaceBridge),
    WorkspaceBundle(HalaNotebookWorkspaceBundle),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum HalaNotebookTopLevelAssetType {
    AssetManifest,
    ReferenceNotebook,
    FoundationPacket,
    FoundationBundle,
    FoundationFreezeReadinessReport,
    WorkspaceEntry,
    WorkspaceRouteCatalog,
    SamplePack,
    HardwarePromotionEvaluation,
    WorkspaceSessionResultObjectPack,
    ExecutionRecoveryCachePack,
    NotebookSessionObject,
    CellExecutionTrace,
    VariableSnapshot,
    RecoveryRecord,
    ShellWorkspaceBridge,
    WorkspaceBundle,
}

fn hala_notebook_validation_report(
    code: &str,
    severity: &str,
    message: &str,
    context: &[(&str, Value)],
) -> HalaNotebookDiagnostic {
    HalaNotebookDiagnostic {
        code: code.to_owned(),
        severity: severity.to_owned(),
        message: message.to_owned(),
        context: context
            .iter()
            .map(|(key, value)| ((*key).to_owned(), value.clone()))
            .collect(),
    }
}

fn hala_notebook_compact_json<T>(value: &T) -> String
where
    T: Serialize,
{
    serde_json::to_string(value).expect("notebook compact json serialization should succeed")
}

fn hala_notebook_trace_key(
    trace: &crate::foundation::HalaNotebookCellExecutionTrace,
) -> (String, u64) {
    (trace.cell_id.clone(), trace.execution_index)
}

fn hala_notebook_workspace_bundle_asset_id(sample_pack_id: &str) -> String {
    format!("workspace_bundle:{sample_pack_id}")
}

fn hala_notebook_shell_bridge_asset_id(sample_pack_id: &str) -> String {
    format!("shell_workspace_bridge:{sample_pack_id}")
}

fn hala_notebook_workspace_result_pack_asset_id(sample_pack_id: &str) -> String {
    format!("workspace_session_result_object_pack:{sample_pack_id}")
}

fn hala_notebook_recovery_cache_pack_asset_id(sample_pack_id: &str) -> String {
    format!("execution_recovery_cache_pack:{sample_pack_id}")
}

fn hala_notebook_reference_ipynb_asset_id(sample_pack_id: &str) -> String {
    format!("reference_ipynb:{sample_pack_id}")
}

fn hala_notebook_formal_object_value(asset_id: &str) -> Option<Value> {
    if let Some(sample_pack_id) = asset_id.strip_prefix("notebook_session_object:") {
        let sample_pack = hala_notebook_sample_pack_by_id(sample_pack_id)?;
        return Some(hala_notebook_json_value(
            &sample_pack.workspace_result_pack.session_object,
        ));
    }
    if let Some(sample_pack_id) = asset_id.strip_prefix("recovery_record:") {
        let sample_pack = hala_notebook_sample_pack_by_id(sample_pack_id)?;
        return Some(hala_notebook_json_value(
            &sample_pack.recovery_cache_pack.recovery_record,
        ));
    }
    if let Some(rest) = asset_id.strip_prefix("cell_execution_trace:") {
        let (sample_pack_id, trace_key) = rest.split_once(':')?;
        let (cell_id, execution_index_text) = trace_key.rsplit_once('#')?;
        let execution_index = execution_index_text.parse::<u64>().ok()?;
        let sample_pack = hala_notebook_sample_pack_by_id(sample_pack_id)?;
        let trace = sample_pack
            .recovery_cache_pack
            .execution_traces
            .iter()
            .find(|trace| trace.cell_id == cell_id && trace.execution_index == execution_index)?;
        return Some(hala_notebook_json_value(trace));
    }
    if let Some(rest) = asset_id.strip_prefix("variable_snapshot:") {
        let (sample_pack_id, snapshot_id) = rest.split_once(':')?;
        let sample_pack = hala_notebook_sample_pack_by_id(sample_pack_id)?;
        let snapshot = sample_pack
            .recovery_cache_pack
            .variable_snapshots
            .iter()
            .find(|snapshot| snapshot.snapshot_id == snapshot_id)?;
        return Some(hala_notebook_json_value(snapshot));
    }
    None
}

fn hala_notebook_sample_pack_by_id(
    sample_pack_id: &str,
) -> Option<HalaNotebookUsabilityInteractionRegressionSamplePack> {
    match sample_pack_id {
        "notebook-kernel-teaching-sample" => Some(hala_notebook_teaching_sample_pack()),
        "script-engineering-reproduction-experiment" => {
            Some(hala_notebook_research_reproduction_sample_pack())
        }
        "interactive-usability-regression-pack" => {
            Some(crate::foundation::hala_notebook_interactive_usability_regression_pack())
        }
        _ => None,
    }
}

fn hala_notebook_value_as_object(value: Option<&Value>) -> Option<&serde_json::Map<String, Value>> {
    value.and_then(Value::as_object)
}

fn hala_notebook_value_as_array(value: Option<&Value>) -> Option<&Vec<Value>> {
    value.and_then(Value::as_array)
}

fn hala_notebook_value_as_string(value: Option<&Value>) -> Option<&str> {
    value.and_then(Value::as_str)
}

fn hala_notebook_value_as_usize(value: Option<&Value>) -> Option<usize> {
    match value {
        Some(Value::Number(number)) => number
            .as_u64()
            .map(|raw| raw as usize)
            .or_else(|| number.as_i64().map(|raw| raw.max(0) as usize)),
        _ => None,
    }
}

fn hala_notebook_canonical_surface_name(surface: &str) -> &'static str {
    match surface {
        "desktop_shell.workspace" | "desktop_workspace" => "desktop_shell.workspace",
        "task_scheduler" | "unified_task_scheduler" => "unified_task_scheduler",
        "project_space" => "project_space",
        _ => "",
    }
}

fn hala_notebook_register_asset_alias(asset_index: &mut BTreeSet<String>, asset_path: &str) {
    if asset_path.is_empty() {
        return;
    }
    asset_index.insert(asset_path.to_owned());
    if let Some(stripped) = asset_path.strip_suffix(".json") {
        asset_index.insert(stripped.to_owned());
    }
}

fn hala_notebook_foundation_bundle_asset_index(
    bundle: &HalaNotebookFoundationBundle,
) -> BTreeSet<String> {
    let mut asset_index = BTreeSet::new();

    for relative_path in bundle.asset_manifest.values() {
        hala_notebook_register_asset_alias(&mut asset_index, relative_path);
    }
    for formal_object in &bundle.formal_objects {
        hala_notebook_register_asset_alias(&mut asset_index, &formal_object.asset_path);
    }
    for formal_asset_pack in &bundle.formal_asset_packs {
        hala_notebook_register_asset_alias(&mut asset_index, &formal_asset_pack.asset_path);
    }
    for template_asset in &bundle.template_assets {
        hala_notebook_register_asset_alias(&mut asset_index, &template_asset.asset_path);
    }
    for regression_sample in &bundle.regression_samples {
        hala_notebook_register_asset_alias(&mut asset_index, &regression_sample.asset_path);
        hala_notebook_register_asset_alias(
            &mut asset_index,
            &regression_sample.workspace_result_pack.asset_path,
        );
        hala_notebook_register_asset_alias(
            &mut asset_index,
            &regression_sample.recovery_cache_pack.asset_path,
        );
    }
    for shell_workspace_bridge in &bundle.shell_workspace_bridges {
        hala_notebook_register_asset_alias(&mut asset_index, &shell_workspace_bridge.asset_path);
    }

    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle.hardware_promotion_evaluation.asset_path,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle.foundation_freeze_readiness_report.asset_path,
    );
    hala_notebook_register_asset_alias(&mut asset_index, &bundle.workspace_entry.asset_path);
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle.workspace_entry.route_catalog.asset_path,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle
            .workspace_entry
            .foundation_packet
            .shared_foundation_alignment
            .runtime_error_model,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle
            .workspace_entry
            .foundation_packet
            .shared_foundation_alignment
            .diagnostic_tags,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle
            .workspace_entry
            .foundation_packet
            .shared_foundation_alignment
            .allocator_and_object_pool,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle
            .workspace_entry
            .foundation_packet
            .shared_foundation_alignment
            .array_tensor_sparse_container,
    );
    hala_notebook_register_asset_alias(
        &mut asset_index,
        &bundle
            .workspace_entry
            .foundation_packet
            .shared_foundation_alignment
            .numeric_special_core,
    );
    for runtime_alignment in &bundle.workspace_entry.foundation_packet.runtime_alignment {
        hala_notebook_register_asset_alias(&mut asset_index, runtime_alignment);
    }

    asset_index
}

fn hala_notebook_stage_deliverable_asset_resolved(
    bundle: &HalaNotebookFoundationBundle,
    asset_index: &BTreeSet<String>,
    deliverable: &HalaNotebookStageDeliverable,
) -> bool {
    if asset_index.contains(&deliverable.asset_path) {
        return true;
    }

    let normalized_prefix = deliverable.asset_path.trim_end_matches('/');
    if normalized_prefix.is_empty() {
        return false;
    }
    let prefix = format!("{normalized_prefix}/");

    bundle
        .asset_manifest
        .values()
        .any(|relative_path| relative_path.starts_with(&prefix))
        || bundle.shell_workspace_bridges.iter().any(|bridge| {
            bridge.asset_path == normalized_prefix || bridge.asset_path.starts_with(&prefix)
        })
}

fn hala_notebook_validate_frozen_object_contract(
    diagnostics: &mut Vec<HalaNotebookDiagnostic>,
    frozen_diagnostic_tags: &BTreeSet<String>,
    sample_pack_id: &str,
    object_kind: &str,
    object_id: &str,
    schema_version: u32,
    version_tag: &str,
    workspace_entry: &str,
    scheduler_entry: &str,
    project_entry: &str,
    diagnostic_tags: &[String],
) -> bool {
    let mut valid = true;

    if schema_version != HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_OBJECT_SCHEMA_MISMATCH",
            "warning",
            "frozen notebook object does not use the shared schema version",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("object_kind", json!(object_kind)),
                ("object_id", json!(object_id)),
                ("schema_version", json!(schema_version)),
                (
                    "expected_schema_version",
                    json!(HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION),
                ),
            ],
        ));
        valid = false;
    }

    if version_tag != HALA_NOTEBOOK_OBJECT_VERSION_TAG {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_OBJECT_VERSION_TAG_MISMATCH",
            "warning",
            "frozen notebook object does not use the shared version semantics tag",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("object_kind", json!(object_kind)),
                ("object_id", json!(object_id)),
                ("version_tag", json!(version_tag)),
                (
                    "expected_version_tag",
                    json!(HALA_NOTEBOOK_OBJECT_VERSION_TAG),
                ),
            ],
        ));
        valid = false;
    }

    let mut route_mismatches = Vec::new();
    if workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY {
        route_mismatches.push(json!({
            "field": "workspace_entry",
            "actual": workspace_entry,
            "expected": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        }));
    }
    if scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY {
        route_mismatches.push(json!({
            "field": "scheduler_entry",
            "actual": scheduler_entry,
            "expected": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        }));
    }
    if project_entry != HALA_NOTEBOOK_PROJECT_ENTRY {
        route_mismatches.push(json!({
            "field": "project_entry",
            "actual": project_entry,
            "expected": HALA_NOTEBOOK_PROJECT_ENTRY,
        }));
    }
    if !route_mismatches.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_OBJECT_ROUTE_MISMATCH",
            "warning",
            "frozen notebook object is not routed through the shared workspace, scheduler, and project entrypoints",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("object_kind", json!(object_kind)),
                ("object_id", json!(object_id)),
                ("route_mismatches", Value::Array(route_mismatches)),
            ],
        ));
        valid = false;
    }

    let invalid_diagnostic_tags: Vec<String> = diagnostic_tags
        .iter()
        .filter(|tag| !frozen_diagnostic_tags.contains(*tag))
        .cloned()
        .collect::<BTreeSet<String>>()
        .into_iter()
        .collect();
    if !invalid_diagnostic_tags.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_OBJECT_DIAGNOSTIC_TAG_INVALID",
            "warning",
            "frozen notebook object carries diagnostic tags outside the shared runtime diagnostic tag set",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("object_kind", json!(object_kind)),
                ("object_id", json!(object_id)),
                ("invalid_diagnostic_tags", json!(invalid_diagnostic_tags)),
                (
                    "expected_diagnostic_tags",
                    json!(
                        frozen_diagnostic_tags
                            .iter()
                            .cloned()
                            .collect::<Vec<String>>()
                    ),
                ),
            ],
        ));
        valid = false;
    }

    valid
}

fn hala_notebook_validate_session_workspace_targets(
    diagnostics: &mut Vec<HalaNotebookDiagnostic>,
    sample_pack_id: &str,
    session_object: &crate::foundation::HalaNotebookSessionObject,
) -> bool {
    let expected_targets: BTreeSet<String> = crate::foundation::HALA_NOTEBOOK_INTEGRATION_TARGETS
        .iter()
        .map(|target| (*target).to_owned())
        .collect();
    let actual_targets: BTreeSet<String> =
        session_object.workspace_targets.iter().cloned().collect();

    if actual_targets == expected_targets {
        return true;
    }

    diagnostics.push(hala_notebook_validation_report(
        "HALA_NOTEBOOK_SAMPLE_SESSION_TARGET_MISMATCH",
        "warning",
        "notebook session object workspace targets do not match the frozen integration target set",
        &[
            ("sample_pack_id", json!(sample_pack_id)),
            ("session_id", json!(session_object.session_id)),
            (
                "workspace_targets",
                json!(actual_targets.into_iter().collect::<Vec<String>>()),
            ),
            (
                "expected_workspace_targets",
                json!(expected_targets.into_iter().collect::<Vec<String>>()),
            ),
        ],
    ));
    false
}

fn hala_notebook_runtime_status_is_shared(runtime_status: &str) -> bool {
    if HALA_NOTEBOOK_RUNTIME_STATUS_ALLOWLIST.contains(&runtime_status) {
        return true;
    }
    if HALA_NOTEBOOK_PRIVATE_RUNTIME_PREFIXES
        .iter()
        .any(|prefix| runtime_status.starts_with(prefix))
    {
        return false;
    }
    HALA_NOTEBOOK_RUNTIME_STATUS_PREFIXES
        .iter()
        .any(|prefix| runtime_status.starts_with(prefix))
}

fn hala_notebook_error_domain_is_shared(error_domain: &str) -> bool {
    error_domain.starts_with(HALA_NOTEBOOK_ERROR_DOMAIN_PREFIX)
        && !HALA_NOTEBOOK_PRIVATE_ERROR_DOMAIN_PREFIXES
            .iter()
            .any(|prefix| error_domain.starts_with(prefix))
}

fn hala_notebook_validate_runtime_error_model_contract(
    diagnostics: &mut Vec<HalaNotebookDiagnostic>,
    sample_pack_id: &str,
    object_kind: &str,
    object_id: &str,
    runtime_status: &str,
    error_domain: Option<&str>,
) -> bool {
    let mut valid = true;

    if !hala_notebook_runtime_status_is_shared(runtime_status) {
        let mut expected_runtime_status_namespace: Vec<String> =
            HALA_NOTEBOOK_RUNTIME_STATUS_ALLOWLIST
                .iter()
                .map(|status| (*status).to_owned())
                .collect();
        expected_runtime_status_namespace.extend(
            HALA_NOTEBOOK_RUNTIME_STATUS_PREFIXES
                .iter()
                .map(|prefix| format!("{prefix}*")),
        );
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_RUNTIME_STATUS_INVALID",
            "warning",
            "frozen notebook object runtime status is outside the shared runtime status namespace",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("object_kind", json!(object_kind)),
                ("object_id", json!(object_id)),
                ("runtime_status", json!(runtime_status)),
                (
                    "expected_runtime_status_namespace",
                    json!(expected_runtime_status_namespace),
                ),
            ],
        ));
        valid = false;
    }

    if let Some(error_domain) = error_domain {
        if !hala_notebook_error_domain_is_shared(error_domain) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_ERROR_DOMAIN_INVALID",
                "warning",
                "frozen notebook object error domain is outside the shared runtime error-domain namespace",
                &[
                    ("sample_pack_id", json!(sample_pack_id)),
                    ("object_kind", json!(object_kind)),
                    ("object_id", json!(object_id)),
                    ("error_domain", json!(error_domain)),
                    (
                        "expected_error_domain_namespace",
                        json!(format!("{HALA_NOTEBOOK_ERROR_DOMAIN_PREFIX}*")),
                    ),
                ],
            ));
            valid = false;
        }
    }

    valid
}

fn hala_notebook_validate_pack_route_contract(
    diagnostics: &mut Vec<HalaNotebookDiagnostic>,
    sample_pack_id: &str,
    pack_kind: &str,
    asset_path: &str,
    schema_version: u32,
    version_tag: &str,
    workspace_entry: &str,
    scheduler_entry: &str,
    project_entry: &str,
) -> bool {
    let mut valid = true;

    if schema_version != HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_PACK_SCHEMA_MISMATCH",
            "warning",
            "frozen notebook asset pack does not use the shared schema version",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("pack_kind", json!(pack_kind)),
                ("asset_path", json!(asset_path)),
                ("schema_version", json!(schema_version)),
                (
                    "expected_schema_version",
                    json!(HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION),
                ),
            ],
        ));
        valid = false;
    }

    if version_tag != HALA_NOTEBOOK_OBJECT_VERSION_TAG {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_PACK_VERSION_TAG_MISMATCH",
            "warning",
            "frozen notebook asset pack does not use the shared version semantics tag",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("pack_kind", json!(pack_kind)),
                ("asset_path", json!(asset_path)),
                ("version_tag", json!(version_tag)),
                (
                    "expected_version_tag",
                    json!(HALA_NOTEBOOK_OBJECT_VERSION_TAG),
                ),
            ],
        ));
        valid = false;
    }

    let mut route_mismatches = Vec::new();
    if workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY {
        route_mismatches.push(json!({
            "field": "workspace_entry",
            "actual": workspace_entry,
            "expected": HALA_NOTEBOOK_WORKSPACE_ENTRY,
        }));
    }
    if scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY {
        route_mismatches.push(json!({
            "field": "scheduler_entry",
            "actual": scheduler_entry,
            "expected": HALA_NOTEBOOK_SCHEDULER_ENTRY,
        }));
    }
    if project_entry != HALA_NOTEBOOK_PROJECT_ENTRY {
        route_mismatches.push(json!({
            "field": "project_entry",
            "actual": project_entry,
            "expected": HALA_NOTEBOOK_PROJECT_ENTRY,
        }));
    }
    if !route_mismatches.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_PACK_ROUTE_MISMATCH",
            "warning",
            "frozen notebook asset pack is not routed through the shared workspace, scheduler, and project entrypoints",
            &[
                ("sample_pack_id", json!(sample_pack_id)),
                ("pack_kind", json!(pack_kind)),
                ("asset_path", json!(asset_path)),
                ("route_mismatches", Value::Array(route_mismatches)),
            ],
        ));
        valid = false;
    }

    valid
}

fn hala_notebook_validate_sample_pack_impl(
    sample_pack: &HalaNotebookUsabilityInteractionRegressionSamplePack,
) -> HalaNotebookValidationReport {
    let mut diagnostics = Vec::new();
    let mut valid = true;
    let session_object = &sample_pack.workspace_result_pack.session_object;
    let recovery_cache_pack = &sample_pack.recovery_cache_pack;
    let workflow_map: BTreeMap<String, HalaNotebookWorkflowContract> =
        hala_notebook_workflow_contracts()
            .into_iter()
            .map(|workflow| (workflow.workflow_id.clone(), workflow))
            .collect();
    let acceptance_gate_ids: BTreeSet<String> = hala_notebook_acceptance_gates()
        .into_iter()
        .map(|gate| gate.gate_id)
        .collect();
    let internal_validation_capability_ids: BTreeSet<String> =
        crate::foundation::hala_notebook_capability_contracts()
            .into_iter()
            .filter(|contract| {
                contract.commitment
                    == crate::foundation::HalaNotebookCommitmentLevel::InternalValidation
            })
            .map(|contract| contract.capability_id)
            .collect();
    let session_snapshot_ids: BTreeSet<String> = sample_pack
        .workspace_result_pack
        .variable_snapshots
        .iter()
        .map(|snapshot| snapshot.snapshot_id.clone())
        .collect();
    let recovery_snapshot_ids: BTreeSet<String> = recovery_cache_pack
        .variable_snapshots
        .iter()
        .map(|snapshot| snapshot.snapshot_id.clone())
        .collect();
    let session_trace_keys: BTreeSet<(String, u64)> = sample_pack
        .workspace_result_pack
        .execution_traces
        .iter()
        .map(hala_notebook_trace_key)
        .collect();
    let recovery_trace_keys: BTreeSet<(String, u64)> = recovery_cache_pack
        .execution_traces
        .iter()
        .map(hala_notebook_trace_key)
        .collect();
    let cell_order: BTreeSet<String> = session_object.cell_order.iter().cloned().collect();
    let frozen_diagnostic_tags: BTreeSet<String> = crate::foundation::HALA_NOTEBOOK_DIAGNOSTIC_TAGS
        .iter()
        .map(|tag| (*tag).to_owned())
        .collect();

    if !hala_notebook_validate_frozen_object_contract(
        &mut diagnostics,
        &frozen_diagnostic_tags,
        &sample_pack.sample_pack_id,
        "notebook_session_object",
        &session_object.session_id,
        session_object.schema_version,
        &session_object.version_tag,
        &session_object.workspace_entry,
        &session_object.scheduler_entry,
        &session_object.project_entry,
        &session_object.diagnostic_tags,
    ) {
        valid = false;
    }
    if !hala_notebook_validate_session_workspace_targets(
        &mut diagnostics,
        &sample_pack.sample_pack_id,
        session_object,
    ) {
        valid = false;
    }

    let frozen_reference_profiles: BTreeSet<String> =
        crate::foundation::HALA_NOTEBOOK_REFERENCE_PROFILES
            .iter()
            .map(|profile| (*profile).to_owned())
            .collect();
    if !frozen_reference_profiles.contains(&sample_pack.reference_profile) {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_REFERENCE_PROFILE_INVALID",
            "warning",
            "sample pack reference profile is not part of the frozen notebook reference profile set",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("reference_profile", json!(sample_pack.reference_profile)),
                (
                    "expected_reference_profiles",
                    json!(crate::foundation::HALA_NOTEBOOK_REFERENCE_PROFILES),
                ),
            ],
        ));
        valid = false;
    } else if !internal_validation_capability_ids.contains(&sample_pack.reference_profile) {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_REFERENCE_PROFILE_UNBOUND",
            "warning",
            "sample pack reference profile is not backed by an internal validation capability contract",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("reference_profile", json!(sample_pack.reference_profile)),
                (
                    "internal_validation_capabilities",
                    json!(internal_validation_capability_ids.iter().cloned().collect::<Vec<String>>()),
                ),
            ],
        ));
        valid = false;
    }

    if let Some(workflow) = workflow_map.get(&sample_pack.workflow_id) {
        let mut actual_outputs: BTreeSet<String> = sample_pack
            .workspace_result_pack
            .workflow_outputs
            .iter()
            .cloned()
            .collect();
        actual_outputs.insert(sample_pack.workspace_result_pack.asset_path.clone());
        actual_outputs.insert(sample_pack.recovery_cache_pack.asset_path.clone());
        actual_outputs.insert(sample_pack.asset_path.clone());
        let expected_outputs: BTreeSet<String> = workflow.produced_assets.iter().cloned().collect();
        if !expected_outputs.is_subset(&actual_outputs) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_WORKFLOW_OUTPUT_MISMATCH",
                "warning",
                "sample pack workflow outputs do not cover the frozen workflow contract",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("workflow_id", json!(sample_pack.workflow_id)),
                    ("expected_outputs", json!(workflow.produced_assets)),
                    (
                        "actual_outputs",
                        json!(actual_outputs.into_iter().collect::<Vec<String>>()),
                    ),
                ],
            ));
            valid = false;
        }
    } else {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_WORKFLOW_MISSING",
            "warning",
            "sample pack references an unknown frozen workflow",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("workflow_id", json!(sample_pack.workflow_id)),
            ],
        ));
        valid = false;
    }

    let missing_gate_ids: Vec<String> = sample_pack
        .required_gate_ids
        .iter()
        .filter(|gate_id| !acceptance_gate_ids.contains(*gate_id))
        .cloned()
        .collect();
    if !missing_gate_ids.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_GATE_MISSING",
            "warning",
            "sample pack references acceptance gates that are not frozen",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("missing_gate_ids", json!(missing_gate_ids)),
            ],
        ));
        valid = false;
    }

    if let Some(active_cell_id) = &session_object.active_cell_id {
        if !cell_order.contains(active_cell_id) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_ACTIVE_CELL_INVALID",
                "warning",
                "sample pack active cell is not present in the frozen cell order",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("active_cell_id", json!(active_cell_id)),
                ],
            ));
            valid = false;
        }
    }

    if sample_pack.workspace_result_pack.workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_WORKSPACE_ENTRY_INVALID",
            "warning",
            "sample pack workspace result pack is not routed through the frozen workspace entry",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "workspace_entry",
                    json!(sample_pack.workspace_result_pack.workspace_entry),
                ),
            ],
        ));
        valid = false;
    }

    if !hala_notebook_validate_pack_route_contract(
        &mut diagnostics,
        &sample_pack.sample_pack_id,
        "workspace_session_result_object_pack",
        &sample_pack.workspace_result_pack.asset_path,
        sample_pack.workspace_result_pack.schema_version,
        &sample_pack.workspace_result_pack.version_tag,
        &sample_pack.workspace_result_pack.workspace_entry,
        &sample_pack.workspace_result_pack.scheduler_entry,
        &sample_pack.workspace_result_pack.project_entry,
    ) {
        valid = false;
    }

    if !hala_notebook_validate_pack_route_contract(
        &mut diagnostics,
        &sample_pack.sample_pack_id,
        "execution_recovery_cache_pack",
        &recovery_cache_pack.asset_path,
        recovery_cache_pack.schema_version,
        &recovery_cache_pack.version_tag,
        &recovery_cache_pack.workspace_entry,
        &recovery_cache_pack.scheduler_entry,
        &recovery_cache_pack.project_entry,
    ) {
        valid = false;
    }

    if recovery_cache_pack.session_id != session_object.session_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_SESSION_MISMATCH",
            "warning",
            "recovery cache pack session id does not match the notebook session object",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("workspace_session_id", json!(session_object.session_id)),
                ("recovery_session_id", json!(recovery_cache_pack.session_id)),
            ],
        ));
        valid = false;
    }

    if session_trace_keys != recovery_trace_keys {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_TRACE_MISMATCH",
            "warning",
            "workspace and recovery packs do not carry the same execution traces",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("workspace_trace_count", json!(session_trace_keys.len())),
                ("recovery_trace_count", json!(recovery_trace_keys.len())),
            ],
        ));
        valid = false;
    }

    if session_snapshot_ids != recovery_snapshot_ids {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_SNAPSHOT_MISMATCH",
            "warning",
            "workspace and recovery packs do not carry the same variable snapshots",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "workspace_snapshot_count",
                    json!(session_snapshot_ids.len()),
                ),
                (
                    "recovery_snapshot_count",
                    json!(recovery_snapshot_ids.len()),
                ),
            ],
        ));
        valid = false;
    }

    for trace in &sample_pack.workspace_result_pack.execution_traces {
        if !hala_notebook_validate_frozen_object_contract(
            &mut diagnostics,
            &frozen_diagnostic_tags,
            &sample_pack.sample_pack_id,
            "cell_execution_trace",
            &format!("{}#{}", trace.cell_id, trace.execution_index),
            trace.schema_version,
            &trace.version_tag,
            &trace.workspace_entry,
            &trace.scheduler_entry,
            &trace.project_entry,
            &trace.diagnostic_tags,
        ) {
            valid = false;
        }
        if !hala_notebook_validate_runtime_error_model_contract(
            &mut diagnostics,
            &sample_pack.sample_pack_id,
            "cell_execution_trace",
            &format!("{}#{}", trace.cell_id, trace.execution_index),
            &trace.runtime_status,
            Some(&trace.error_domain),
        ) {
            valid = false;
        }
        if trace.session_id != session_object.session_id {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_TRACE_SESSION_MISMATCH",
                "warning",
                "execution trace session id does not match the notebook session object",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("cell_id", json!(trace.cell_id)),
                    ("trace_session_id", json!(trace.session_id)),
                    ("session_id", json!(session_object.session_id)),
                ],
            ));
            valid = false;
        }
        if !cell_order.contains(&trace.cell_id) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_TRACE_CELL_MISSING",
                "warning",
                "execution trace references a cell that is not present in the frozen session object",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("cell_id", json!(trace.cell_id)),
                ],
            ));
            valid = false;
        }
        let referenced_snapshot_ids: BTreeSet<String> =
            trace.referenced_snapshot_ids.iter().cloned().collect();
        if !referenced_snapshot_ids.is_subset(&session_snapshot_ids) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_TRACE_SNAPSHOT_MISSING",
                "warning",
                "execution trace references snapshots that are not present in the frozen sample pack",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("cell_id", json!(trace.cell_id)),
                    (
                        "referenced_snapshot_ids",
                        json!(trace.referenced_snapshot_ids.clone()),
                    ),
                ],
            ));
            valid = false;
        }
    }

    for snapshot in &sample_pack.workspace_result_pack.variable_snapshots {
        if !hala_notebook_validate_frozen_object_contract(
            &mut diagnostics,
            &frozen_diagnostic_tags,
            &sample_pack.sample_pack_id,
            "variable_snapshot",
            &snapshot.snapshot_id,
            snapshot.schema_version,
            &snapshot.version_tag,
            &snapshot.workspace_entry,
            &snapshot.scheduler_entry,
            &snapshot.project_entry,
            &snapshot.diagnostic_tags,
        ) {
            valid = false;
        }
        if !hala_notebook_validate_runtime_error_model_contract(
            &mut diagnostics,
            &sample_pack.sample_pack_id,
            "variable_snapshot",
            &snapshot.snapshot_id,
            &snapshot.runtime_status,
            None,
        ) {
            valid = false;
        }
        if snapshot.session_id != session_object.session_id {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SAMPLE_SNAPSHOT_SESSION_MISMATCH",
                "warning",
                "variable snapshot session id does not match the notebook session object",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("snapshot_id", json!(snapshot.snapshot_id)),
                    ("snapshot_session_id", json!(snapshot.session_id)),
                    ("session_id", json!(session_object.session_id)),
                ],
            ));
            valid = false;
        }
    }

    let recovery_record = &recovery_cache_pack.recovery_record;
    if !hala_notebook_validate_frozen_object_contract(
        &mut diagnostics,
        &frozen_diagnostic_tags,
        &sample_pack.sample_pack_id,
        "recovery_record",
        &recovery_record.record_id,
        recovery_record.schema_version,
        &recovery_record.version_tag,
        &recovery_record.workspace_entry,
        &recovery_record.scheduler_entry,
        &recovery_record.project_entry,
        &recovery_record.diagnostic_tags,
    ) {
        valid = false;
    }
    if !hala_notebook_validate_runtime_error_model_contract(
        &mut diagnostics,
        &sample_pack.sample_pack_id,
        "recovery_record",
        &recovery_record.record_id,
        &recovery_record.runtime_status,
        Some(&recovery_record.error_domain),
    ) {
        valid = false;
    }
    if recovery_record.session_id != session_object.session_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_RECOVERY_SESSION_MISMATCH",
            "warning",
            "recovery record session id does not match the notebook session object",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("recovery_session_id", json!(recovery_record.session_id)),
                ("session_id", json!(session_object.session_id)),
            ],
        ));
        valid = false;
    }

    if recovery_record.cache_asset_path != recovery_cache_pack.asset_path {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_RECOVERY_CACHE_ASSET_MISMATCH",
            "warning",
            "recovery record cache asset path does not point at the frozen execution recovery cache pack",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("record_id", json!(recovery_record.record_id)),
                ("cache_asset_path", json!(recovery_record.cache_asset_path)),
                (
                    "expected_cache_asset_path",
                    json!(recovery_cache_pack.asset_path),
                ),
            ],
        ));
        valid = false;
    }

    let recovery_snapshot_ids_from_record: BTreeSet<String> =
        recovery_record.snapshot_ids.iter().cloned().collect();
    if !recovery_snapshot_ids_from_record.is_subset(&session_snapshot_ids) {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_RECOVERY_SNAPSHOT_MISSING",
            "warning",
            "recovery record references snapshots that are not present in the frozen sample pack",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("snapshot_ids", json!(recovery_record.snapshot_ids.clone())),
            ],
        ));
        valid = false;
    }

    let restored_cell_ids: BTreeSet<String> =
        recovery_record.restored_cell_ids.iter().cloned().collect();
    if !restored_cell_ids.is_subset(&cell_order) {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_RECOVERY_CELL_MISSING",
            "warning",
            "recovery record references restored cells that are not present in the frozen session object",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("restored_cell_ids", json!(recovery_record.restored_cell_ids.clone())),
            ],
        ));
        valid = false;
    }

    if recovery_cache_pack.debug_profile_id != session_object.debug_profile_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_DEBUG_PROFILE_MISMATCH",
            "warning",
            "recovery cache pack debug profile does not match the notebook session object",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "workspace_debug_profile_id",
                    json!(session_object.debug_profile_id),
                ),
                (
                    "recovery_debug_profile_id",
                    json!(recovery_cache_pack.debug_profile_id),
                ),
            ],
        ));
        valid = false;
    }

    let expected_diagnostic_tags: BTreeSet<String> = sample_pack
        .expected_diagnostic_tags
        .iter()
        .cloned()
        .collect();
    if !expected_diagnostic_tags.is_subset(&frozen_diagnostic_tags) {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_DIAGNOSTIC_TAG_INVALID",
            "warning",
            "sample pack expected diagnostic tags are not aligned with the frozen notebook diagnostic tags",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "expected_diagnostic_tags",
                    json!(sample_pack.expected_diagnostic_tags.clone()),
                ),
            ],
        ));
        valid = false;
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SAMPLE_VALIDATED",
            "info",
            "sample pack satisfies frozen notebook object and workflow invariants",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("workflow_id", json!(sample_pack.workflow_id)),
                ("snapshot_count", json!(session_snapshot_ids.len())),
                ("trace_count", json!(session_trace_keys.len())),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: format!("sample_pack.{}", sample_pack.sample_pack_id),
        valid,
        diagnostics,
    }
}

pub fn hala_notebook_validate_workspace_entry(
    workspace_entry: &HalaNotebookWorkspaceEntry,
) -> HalaNotebookValidationReport {
    let mut diagnostics = Vec::new();
    let mut valid = true;
    let mut sample_id_counts = BTreeMap::<String, usize>::new();
    for sample_pack in &workspace_entry.regression_samples {
        *sample_id_counts
            .entry(sample_pack.sample_pack_id.clone())
            .or_insert(0) += 1;
    }
    let duplicate_sample_ids: Vec<String> = sample_id_counts
        .into_iter()
        .filter_map(|(sample_id, count)| if count > 1 { Some(sample_id) } else { None })
        .collect();
    let reference_profiles: BTreeSet<String> = workspace_entry
        .foundation_packet
        .reference_profiles
        .iter()
        .cloned()
        .collect();
    let internal_validation_capabilities: BTreeSet<String> = workspace_entry
        .foundation_packet
        .internal_validation_capabilities
        .iter()
        .cloned()
        .collect();
    let expected_targets: Vec<String> = crate::foundation::HALA_NOTEBOOK_INTEGRATION_TARGETS
        .iter()
        .map(|target| (*target).to_owned())
        .collect();
    let route_catalog = &workspace_entry.route_catalog;
    let route_ids: Vec<String> = route_catalog
        .routes
        .iter()
        .map(|route| route.route_id.clone())
        .collect();
    let duplicate_route_ids: Vec<String> = route_ids
        .iter()
        .filter(|route_id| {
            route_ids
                .iter()
                .filter(|candidate| *candidate == *route_id)
                .count()
                > 1
        })
        .cloned()
        .collect::<BTreeSet<String>>()
        .into_iter()
        .collect();
    let target_surfaces: Vec<String> = route_catalog
        .routes
        .iter()
        .map(|route| route.target_surface.clone())
        .collect();
    let duplicate_target_surfaces: Vec<String> = target_surfaces
        .iter()
        .filter(|surface| {
            target_surfaces
                .iter()
                .filter(|candidate| *candidate == *surface)
                .count()
                > 1
        })
        .cloned()
        .collect::<BTreeSet<String>>()
        .into_iter()
        .collect();
    let canonical_surfaces: Vec<String> = route_catalog
        .routes
        .iter()
        .map(|route| route.canonical_surface.clone())
        .fold(Vec::new(), |mut acc, surface| {
            if !acc.contains(&surface) {
                acc.push(surface);
            }
            acc
        });
    let expected_missing_surfaces: Vec<String> = HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS
        .iter()
        .filter_map(|surface| {
            let surface = (*surface).to_owned();
            if canonical_surfaces.contains(&surface) {
                None
            } else {
                Some(surface)
            }
        })
        .collect();
    let expected_surface_entries = BTreeMap::from([
        (
            "desktop_shell.workspace".to_owned(),
            HALA_NOTEBOOK_WORKSPACE_ENTRY.to_owned(),
        ),
        (
            "task_scheduler".to_owned(),
            HALA_NOTEBOOK_SCHEDULER_ENTRY.to_owned(),
        ),
        (
            "project_space".to_owned(),
            HALA_NOTEBOOK_PROJECT_ENTRY.to_owned(),
        ),
    ]);

    if workspace_entry.workspace_entry != HALA_NOTEBOOK_WORKSPACE_ENTRY {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ENTRY_ID_INVALID",
            "warning",
            "workspace entry is not using the frozen notebook workspace route",
            &[("workspace_entry", json!(workspace_entry.workspace_entry))],
        ));
        valid = false;
    }

    if workspace_entry.scheduler_entry != HALA_NOTEBOOK_SCHEDULER_ENTRY {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_SCHEDULER_INVALID",
            "warning",
            "workspace entry is not using the frozen notebook scheduler route",
            &[("scheduler_entry", json!(workspace_entry.scheduler_entry))],
        ));
        valid = false;
    }

    if workspace_entry.project_entry != HALA_NOTEBOOK_PROJECT_ENTRY {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_PROJECT_INVALID",
            "warning",
            "workspace entry is not using the frozen notebook project route",
            &[("project_entry", json!(workspace_entry.project_entry))],
        ));
        valid = false;
    }

    if workspace_entry.integration_targets != expected_targets {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_TARGET_MISMATCH",
            "warning",
            "workspace entry integration targets do not match the frozen notebook targets",
            &[
                (
                    "integration_targets",
                    json!(workspace_entry.integration_targets.clone()),
                ),
                ("expected_targets", json!(expected_targets)),
            ],
        ));
        valid = false;
    }

    if route_catalog.workspace_entry_id != workspace_entry.entry_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_ENTRY_MISMATCH",
            "warning",
            "workspace route catalog is not bound to the frozen notebook workspace entry identifier",
            &[
                (
                    "route_catalog_workspace_entry_id",
                    json!(route_catalog.workspace_entry_id.clone()),
                ),
                ("workspace_entry_id", json!(workspace_entry.entry_id.clone())),
            ],
        ));
        valid = false;
    }

    if route_catalog.minimum_integration_targets != expected_targets {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_TARGET_SET_INVALID",
            "warning",
            "workspace route catalog minimum integration targets do not match the frozen notebook target set",
            &[
                (
                    "route_catalog_targets",
                    json!(route_catalog.minimum_integration_targets.clone()),
                ),
                ("expected_targets", json!(expected_targets.clone())),
            ],
        ));
        valid = false;
    }

    let expected_canonical_surfaces: Vec<String> = HALA_NOTEBOOK_CANONICAL_INTEGRATION_TARGETS
        .iter()
        .map(|surface| (*surface).to_owned())
        .collect();
    if route_catalog.minimum_canonical_surfaces != expected_canonical_surfaces {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_SET_INVALID",
            "warning",
            "workspace route catalog canonical minimum surfaces do not match the frozen notebook whole-machine minimum set",
            &[
                (
                    "route_catalog_canonical_surfaces",
                    json!(route_catalog.minimum_canonical_surfaces.clone()),
                ),
                (
                    "expected_canonical_surfaces",
                    json!(expected_canonical_surfaces.clone()),
                ),
            ],
        ));
        valid = false;
    }

    if route_catalog.routes.len() != 3 {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_COUNT_INVALID",
            "warning",
            "workspace route catalog does not expose exactly the frozen notebook minimum three routes",
            &[
                ("route_count", json!(route_catalog.routes.len())),
                ("expected_route_count", json!(3)),
            ],
        ));
        valid = false;
    }

    if !duplicate_route_ids.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_ID_DUPLICATE",
            "warning",
            "workspace route catalog contains duplicate route identifiers",
            &[("duplicate_route_ids", json!(duplicate_route_ids))],
        ));
        valid = false;
    }

    if !duplicate_target_surfaces.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_SURFACE_DUPLICATE",
            "warning",
            "workspace route catalog contains duplicate target surfaces",
            &[(
                "duplicate_target_surfaces",
                json!(duplicate_target_surfaces),
            )],
        ));
        valid = false;
    }

    for route in &route_catalog.routes {
        let expected_frozen_entry_id = expected_surface_entries.get(&route.target_surface);
        if expected_frozen_entry_id.is_none() {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_SURFACE_UNKNOWN",
                "warning",
                "workspace route catalog contains a target surface outside the frozen minimum notebook integration set",
                &[
                    ("route_id", json!(route.route_id.clone())),
                    ("target_surface", json!(route.target_surface.clone())),
                ],
            ));
            valid = false;
            continue;
        }

        let expected_canonical_surface =
            hala_notebook_canonical_surface_name(&route.target_surface);
        if route.canonical_surface != expected_canonical_surface {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_SURFACE_INVALID",
                "warning",
                "workspace route canonical surface does not normalize from the declared route target surface",
                &[
                    ("route_id", json!(route.route_id.clone())),
                    ("target_surface", json!(route.target_surface.clone())),
                    ("canonical_surface", json!(route.canonical_surface.clone())),
                ],
            ));
            valid = false;
        }

        if expected_frozen_entry_id.is_some()
            && route.frozen_entry_id != *expected_frozen_entry_id.unwrap()
        {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_FROZEN_ENTRY_INVALID",
                "warning",
                "workspace route catalog does not preserve the frozen entry identifier for its target surface",
                &[
                    ("route_id", json!(route.route_id.clone())),
                    ("target_surface", json!(route.target_surface.clone())),
                    ("frozen_entry_id", json!(route.frozen_entry_id.clone())),
                    (
                        "expected_frozen_entry_id",
                        json!(expected_frozen_entry_id.unwrap().clone()),
                    ),
                ],
            ));
            valid = false;
        }

        if route.logical_asset.is_empty() {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_WORKSPACE_ROUTE_LOGICAL_ASSET_MISSING",
                "warning",
                "workspace route catalog route is missing a logical asset identifier",
                &[("route_id", json!(route.route_id.clone()))],
            ));
            valid = false;
        }
    }

    if route_catalog.route_count != route_catalog.routes.len() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_COUNT_FIELD_MISMATCH",
            "warning",
            "workspace route catalog route_count does not match the number of declared routes",
            &[
                ("route_count", json!(route_catalog.route_count)),
                ("declared_route_count", json!(route_catalog.routes.len())),
            ],
        ));
        valid = false;
    }

    if route_catalog.canonical_surface_count != canonical_surfaces.len() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_CANONICAL_COUNT_MISMATCH",
            "warning",
            "workspace route catalog canonical surface count does not match the normalized route surfaces",
            &[
                (
                    "canonical_surface_count",
                    json!(route_catalog.canonical_surface_count),
                ),
                (
                    "normalized_canonical_surface_count",
                    json!(canonical_surfaces.len()),
                ),
            ],
        ));
        valid = false;
    }

    if route_catalog.present_surfaces != canonical_surfaces {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_PRESENT_SURFACES_MISMATCH",
            "warning",
            "workspace route catalog present surfaces do not match the normalized route surfaces",
            &[
                (
                    "present_surfaces",
                    json!(route_catalog.present_surfaces.clone()),
                ),
                (
                    "normalized_present_surfaces",
                    json!(canonical_surfaces.clone()),
                ),
            ],
        ));
        valid = false;
    }

    if route_catalog.missing_surfaces != expected_missing_surfaces {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_MISSING_SURFACES_MISMATCH",
            "warning",
            "workspace route catalog missing surfaces do not match the normalized notebook minimum integration gaps",
            &[
                ("missing_surfaces", json!(route_catalog.missing_surfaces.clone())),
                (
                    "expected_missing_surfaces",
                    json!(expected_missing_surfaces.clone()),
                ),
            ],
        ));
        valid = false;
    }

    if route_catalog.has_minimum_integration_set != expected_missing_surfaces.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_MINIMUM_COVERAGE_FLAG_INVALID",
            "warning",
            "workspace route catalog minimum integration coverage flag does not match the normalized route surfaces",
            &[
                (
                    "has_minimum_integration_set",
                    json!(route_catalog.has_minimum_integration_set),
                ),
                (
                    "expected_has_minimum_integration_set",
                    json!(expected_missing_surfaces.is_empty()),
                ),
            ],
        ));
        valid = false;
    }

    if route_catalog.registry_bindings.len() != route_catalog.routes.len() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_COUNT_INVALID",
            "warning",
            "workspace route catalog registry adapter payload count does not match the formal route count",
            &[
                ("binding_count", json!(route_catalog.registry_bindings.len())),
                ("route_count", json!(route_catalog.routes.len())),
            ],
        ));
        valid = false;
    } else {
        for (route, binding) in route_catalog
            .routes
            .iter()
            .zip(route_catalog.registry_bindings.iter())
        {
            if binding.entry_id != workspace_entry.entry_id || binding.route_id != route.route_id {
                diagnostics.push(hala_notebook_validation_report(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_INVALID",
                    "warning",
                    "workspace route registry adapter payload is not aligned with the frozen route catalog",
                    &[
                        ("route_id", json!(route.route_id.clone())),
                        ("binding_entry_id", json!(binding.entry_id.clone())),
                        ("binding_route_id", json!(binding.route_id.clone())),
                        ("workspace_entry_id", json!(workspace_entry.entry_id.clone())),
                    ],
                ));
                valid = false;
            }

            if binding.surface_name != route.target_surface
                || binding.canonical_surface != route.canonical_surface
                || binding.logical_asset != route.logical_asset
                || binding.object_type != route.object_type
                || binding.frozen_entry_id != route.frozen_entry_id
            {
                diagnostics.push(hala_notebook_validation_report(
                    "HALA_NOTEBOOK_WORKSPACE_ROUTE_BINDING_PAYLOAD_MISMATCH",
                    "warning",
                    "workspace route registry adapter payload fields diverge from the frozen route catalog",
                    &[
                        ("route_id", json!(route.route_id.clone())),
                        ("binding", json!(binding)),
                        ("route", json!(route)),
                    ],
                ));
                valid = false;
            }
        }
    }

    if workspace_entry.minimum_integration_set_complete != route_catalog.has_minimum_integration_set
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_MINIMUM_COVERAGE_FLAG_MISMATCH",
            "warning",
            "workspace entry minimum integration coverage flag does not match the notebook route catalog",
            &[
                (
                    "minimum_integration_set_complete",
                    json!(workspace_entry.minimum_integration_set_complete),
                ),
                (
                    "route_catalog_has_minimum_integration_set",
                    json!(route_catalog.has_minimum_integration_set),
                ),
            ],
        ));
        valid = false;
    }

    if !workspace_entry.minimum_integration_set_complete {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_MINIMUM_COVERAGE_NOT_MET",
            "warning",
            "workspace entry does not satisfy the frozen notebook minimum integration route set",
            &[("entry_id", json!(workspace_entry.entry_id.clone()))],
        ));
        valid = false;
    }

    let missing_reference_capabilities: Vec<String> = reference_profiles
        .difference(&internal_validation_capabilities)
        .cloned()
        .collect();
    if !missing_reference_capabilities.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_REFERENCE_PROFILE_UNBOUND",
            "warning",
            "workspace entry foundation packet exposes reference profiles that are not backed by internal validation capabilities",
            &[
                (
                    "reference_profiles",
                    json!(reference_profiles.iter().cloned().collect::<Vec<String>>()),
                ),
                (
                    "internal_validation_capabilities",
                    json!(internal_validation_capabilities
                        .iter()
                        .cloned()
                        .collect::<Vec<String>>()),
                ),
                (
                    "missing_reference_capabilities",
                    json!(missing_reference_capabilities),
                ),
            ],
        ));
        valid = false;
    }

    if !duplicate_sample_ids.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_DUPLICATE_SAMPLE_ID",
            "warning",
            "workspace entry contains duplicate regression sample identifiers",
            &[("duplicate_sample_ids", json!(duplicate_sample_ids))],
        ));
        valid = false;
    }

    for sample_pack in &workspace_entry.regression_samples {
        let sample_validation = hala_notebook_validate_sample_pack_impl(sample_pack);
        let sample_valid = sample_validation.valid;
        diagnostics.extend(sample_validation.diagnostics);
        if !sample_valid {
            valid = false;
        }

        let acceptance = hala_notebook_acceptance_for_sample_pack(sample_pack, None, None);
        if !acceptance.passed {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_WORKSPACE_ACCEPTANCE_FAILED",
                "warning",
                "workspace entry references a regression sample that does not satisfy the frozen acceptance gates",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("failing_gate_ids", json!(acceptance.failing_gate_ids)),
                ],
            ));
            valid = false;
        }
    }

    if workspace_entry
        .hardware_promotion_evaluation
        .runtime_alignment
        != workspace_entry.foundation_packet.runtime_alignment
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_RUNTIME_ALIGNMENT_MISMATCH",
            "warning",
            "workspace entry hardware evaluation runtime alignment does not match the frozen foundation packet",
            &[
                (
                    "hardware_runtime_alignment",
                    json!(workspace_entry
                        .hardware_promotion_evaluation
                        .runtime_alignment
                        .clone()),
                ),
                (
                    "foundation_runtime_alignment",
                    json!(workspace_entry.foundation_packet.runtime_alignment.clone()),
                ),
            ],
        ));
        valid = false;
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_WORKSPACE_ENTRY_VALIDATED",
            "info",
            "workspace entry is aligned with frozen notebook samples, acceptance gates, and the minimum three-route notebook integration set",
            &[
                (
                    "regression_sample_count",
                    json!(workspace_entry.regression_samples.len()),
                ),
                (
                    "integration_target_count",
                    json!(workspace_entry.integration_targets.len()),
                ),
                ("route_count", json!(route_catalog.routes.len())),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: "workspace_entry.interactive_notebook_kernel".to_owned(),
        valid,
        diagnostics,
    }
}

pub fn hala_notebook_validate_shell_workspace_bridge_for_sample(
    sample_pack: &HalaNotebookUsabilityInteractionRegressionSamplePack,
    bridge: Option<&HalaNotebookShellWorkspaceBridge>,
) -> HalaNotebookValidationReport {
    let owned_bridge: HalaNotebookShellWorkspaceBridge;
    let bridge = match bridge {
        Some(bridge) => bridge,
        None => {
            owned_bridge = hala_notebook_shell_workspace_bridge(&sample_pack.sample_pack_id)
                .unwrap_or_else(|| {
                    panic!(
                        "missing notebook shell workspace bridge for sample {}",
                        sample_pack.sample_pack_id
                    )
                });
            &owned_bridge
        }
    };

    let mut diagnostics = Vec::new();
    let mut valid = true;
    let session_object = &sample_pack.workspace_result_pack.session_object;
    let recovery_record = &sample_pack.recovery_cache_pack.recovery_record;
    let trace_entries = &sample_pack.workspace_result_pack.execution_traces;
    let snapshot_entries = &sample_pack.workspace_result_pack.variable_snapshots;
    let environment_variables = hala_notebook_value_as_object(
        bridge
            .workspace_session_payload
            .get("environment_variables"),
    );
    let result_entries = hala_notebook_value_as_array(bridge.result_dock_payload.get("entries"));
    let open_documents =
        hala_notebook_value_as_array(bridge.crash_recovery_snapshot_payload.get("open_documents"));
    let unsaved_changes = hala_notebook_value_as_array(
        bridge
            .crash_recovery_snapshot_payload
            .get("unsaved_changes"),
    );
    let expected_trace_count = trace_entries.len();
    let expected_snapshot_count = snapshot_entries.len();
    let expected_workspace_session_json =
        hala_notebook_compact_json(&bridge.workspace_session_payload);
    let expected_active_context_json = hala_notebook_compact_json(&bridge.active_context_payload);
    let expected_layout_state_json = hala_notebook_compact_json(&bridge.layout_payload);
    let expected_result_dock_json = hala_notebook_compact_json(&bridge.result_dock_payload);
    let expected_crash_recovery_snapshot_json =
        hala_notebook_compact_json(&bridge.crash_recovery_snapshot_payload);

    if bridge.packet != HALA_NOTEBOOK_SHELL_BRIDGE_PACKET {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_PACKET_INVALID",
            "warning",
            "shell workspace bridge does not use the frozen notebook shell bridge packet id",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("packet", json!(bridge.packet)),
            ],
        ));
        valid = false;
    }

    if bridge.sample_pack_id != sample_pack.sample_pack_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_SAMPLE_ID_MISMATCH",
            "warning",
            "shell workspace bridge sample id does not match the frozen sample pack",
            &[
                ("bridge_sample_pack_id", json!(bridge.sample_pack_id)),
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
            ],
        ));
        valid = false;
    }

    if bridge.session_id != session_object.session_id {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_SESSION_ID_MISMATCH",
            "warning",
            "shell workspace bridge session id does not match the notebook session object",
            &[
                ("bridge_session_id", json!(bridge.session_id)),
                ("session_id", json!(session_object.session_id)),
            ],
        ));
        valid = false;
    }

    let expected_asset_path = format!("shell_workspace_bridges/{}", sample_pack.sample_pack_id);
    if bridge.asset_path != expected_asset_path {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_ASSET_PATH_INVALID",
            "warning",
            "shell workspace bridge asset path is not aligned with the frozen desktop shell bridge route",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("expected_asset_path", json!(expected_asset_path)),
                ("actual_asset_path", json!(bridge.asset_path)),
            ],
        ));
        valid = false;
    }

    for (json_field, actual_value, expected_value) in [
        (
            "workspace_session_json",
            bridge.workspace_session_json.as_str(),
            expected_workspace_session_json.as_str(),
        ),
        (
            "active_context_json",
            bridge.active_context_json.as_str(),
            expected_active_context_json.as_str(),
        ),
        (
            "layout_state_json",
            bridge.layout_state_json.as_str(),
            expected_layout_state_json.as_str(),
        ),
        (
            "result_dock_json",
            bridge.result_dock_json.as_str(),
            expected_result_dock_json.as_str(),
        ),
        (
            "crash_recovery_snapshot_json",
            bridge.crash_recovery_snapshot_json.as_str(),
            expected_crash_recovery_snapshot_json.as_str(),
        ),
    ] {
        if actual_value != expected_value {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SHELL_BRIDGE_NATIVE_JSON_MISMATCH",
                "warning",
                "shell workspace bridge shell-state json mirror is not aligned with the structured payload",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("json_field", json!(json_field)),
                    ("expected_value", json!(expected_value)),
                    ("actual_value", json!(actual_value)),
                ],
            ));
            valid = false;
        }
    }

    for (recovery_field, actual_value, expected_value) in [
        (
            "session_state_json",
            hala_notebook_value_as_string(
                bridge
                    .crash_recovery_snapshot_payload
                    .get("session_state_json"),
            ),
            Some(bridge.workspace_session_json.as_str()),
        ),
        (
            "active_context_json",
            hala_notebook_value_as_string(
                bridge
                    .crash_recovery_snapshot_payload
                    .get("active_context_json"),
            ),
            Some(bridge.active_context_json.as_str()),
        ),
        (
            "layout_state_json",
            hala_notebook_value_as_string(
                bridge
                    .crash_recovery_snapshot_payload
                    .get("layout_state_json"),
            ),
            Some(bridge.layout_state_json.as_str()),
        ),
    ] {
        if actual_value != expected_value {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_JSON_REFERENCE_MISMATCH",
                "warning",
                "shell workspace bridge recovery snapshot payload does not reference the canonical shell-state json mirrors",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("recovery_field", json!(recovery_field)),
                    ("expected_value", json!(expected_value)),
                    ("actual_value", json!(actual_value)),
                ],
            ));
            valid = false;
        }
    }

    let expected_env = [
        (
            "HALA_NOTEBOOK_SAMPLE_PACK",
            sample_pack.sample_pack_id.as_str(),
        ),
        (
            "HALA_NOTEBOOK_SESSION_ID",
            session_object.session_id.as_str(),
        ),
        ("HALA_NOTEBOOK_PATH", session_object.notebook_path.as_str()),
        ("HALA_NOTEBOOK_KERNEL", session_object.kernel_name.as_str()),
        (
            "HALA_NOTEBOOK_EXECUTION_PROFILE",
            session_object.execution_profile_id.as_str(),
        ),
        (
            "HALA_NOTEBOOK_DEBUG_PROFILE",
            session_object.debug_profile_id.as_str(),
        ),
        ("HALA_WORKSPACE_ENTRY", HALA_NOTEBOOK_WORKSPACE_ENTRY),
        ("HALA_SCHEDULER_ENTRY", HALA_NOTEBOOK_SCHEDULER_ENTRY),
        ("HALA_PROJECT_ENTRY", HALA_NOTEBOOK_PROJECT_ENTRY),
    ];

    for (key, expected_value) in expected_env {
        let actual_value =
            environment_variables.and_then(|env| hala_notebook_value_as_string(env.get(key)));
        if actual_value != Some(expected_value) {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_SHELL_BRIDGE_ENVIRONMENT_MISMATCH",
                "warning",
                "shell workspace bridge environment variables do not match the frozen notebook contracts",
                &[
                    ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                    ("environment_key", json!(key)),
                    ("expected_value", json!(expected_value)),
                    ("actual_value", json!(actual_value)),
                ],
            ));
            valid = false;
        }
    }

    if hala_notebook_value_as_string(bridge.workspace_session_payload.get("state"))
        != Some("Active")
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_WORKSPACE_STATE_INVALID",
            "warning",
            "shell workspace bridge session payload is not marked active",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "state",
                    json!(hala_notebook_value_as_string(
                        bridge.workspace_session_payload.get("state")
                    )),
                ),
            ],
        ));
        valid = false;
    }

    if hala_notebook_value_as_string(bridge.active_context_payload.get("context_type"))
        != Some("Notebook")
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_CONTEXT_TYPE_INVALID",
            "warning",
            "shell workspace bridge active context is not anchored to the notebook context type",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "context_type",
                    json!(hala_notebook_value_as_string(
                        bridge.active_context_payload.get("context_type")
                    )),
                ),
            ],
        ));
        valid = false;
    }

    if hala_notebook_value_as_string(bridge.active_context_payload.get("active_document_id"))
        .unwrap_or("")
        .is_empty()
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_DOCUMENT_MISSING",
            "warning",
            "shell workspace bridge active context is missing the active notebook document id",
            &[("sample_pack_id", json!(sample_pack.sample_pack_id))],
        ));
        valid = false;
    }

    if hala_notebook_value_as_string(bridge.active_context_payload.get("active_panel_id"))
        .unwrap_or("")
        .is_empty()
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_PANEL_MISSING",
            "warning",
            "shell workspace bridge active context is missing the active notebook panel id",
            &[("sample_pack_id", json!(sample_pack.sample_pack_id))],
        ));
        valid = false;
    }

    if hala_notebook_value_as_string(bridge.active_context_payload.get("active_project_id"))
        .unwrap_or("")
        .is_empty()
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_ACTIVE_PROJECT_MISSING",
            "warning",
            "shell workspace bridge active context is missing the active project id",
            &[("sample_pack_id", json!(sample_pack.sample_pack_id))],
        ));
        valid = false;
    }

    let actual_result_entry_count = result_entries.map_or(0, |entries| entries.len());
    let expected_result_entry_count = expected_trace_count + expected_snapshot_count + 2;
    if actual_result_entry_count != expected_result_entry_count {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_COUNT_MISMATCH",
            "warning",
            "shell workspace bridge result dock does not cover the frozen workspace pack, traces, snapshots, and recovery record one-to-one",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "expected_result_entry_count",
                    json!(expected_result_entry_count),
                ),
                ("actual_result_entry_count", json!(actual_result_entry_count)),
            ],
        ));
        valid = false;
    }

    let max_entries =
        hala_notebook_value_as_usize(bridge.result_dock_payload.get("max_entries")).unwrap_or(0);
    if max_entries < actual_result_entry_count {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_CAPACITY_INVALID",
            "warning",
            "shell workspace bridge result dock capacity is smaller than the emitted result entry set",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("max_entries", json!(max_entries)),
                ("actual_result_entry_count", json!(actual_result_entry_count)),
            ],
        ));
        valid = false;
    }

    let mut total_result_bytes = 0usize;
    let mut trace_log_keys = BTreeSet::new();
    let mut snapshot_result_ids = BTreeSet::new();
    let mut session_report_found = false;
    let mut recovery_report_found = false;

    if let Some(entries) = result_entries {
        for entry in entries {
            let Some(entry_object) = entry.as_object() else {
                continue;
            };

            total_result_bytes +=
                hala_notebook_value_as_usize(entry_object.get("data_size_bytes")).unwrap_or(0);

            let metadata = hala_notebook_value_as_object(entry_object.get("metadata"));
            let result_type =
                hala_notebook_value_as_string(entry_object.get("result_type")).unwrap_or("");

            if result_type == "Log" {
                if let Some(metadata) = metadata {
                    trace_log_keys.insert((
                        hala_notebook_value_as_string(metadata.get("cell_id"))
                            .unwrap_or("")
                            .to_owned(),
                        hala_notebook_value_as_string(entry_object.get("title"))
                            .unwrap_or("")
                            .to_owned(),
                    ));
                }
            }

            if let Some(metadata) = metadata {
                if let Some(snapshot_id) =
                    hala_notebook_value_as_string(metadata.get("snapshot_id"))
                {
                    snapshot_result_ids.insert(snapshot_id.to_owned());
                }

                if result_type == "Report" {
                    let asset_path =
                        hala_notebook_value_as_string(metadata.get("asset_path")).unwrap_or("");
                    if asset_path == sample_pack.workspace_result_pack.asset_path
                        && hala_notebook_value_as_string(metadata.get("session_id"))
                            == Some(session_object.session_id.as_str())
                    {
                        session_report_found = true;
                    }
                    if asset_path == recovery_record.asset_path
                        && hala_notebook_value_as_string(metadata.get("record_id"))
                            == Some(recovery_record.record_id.as_str())
                    {
                        recovery_report_found = true;
                    }
                }
            }
        }
    }

    let max_total_bytes =
        hala_notebook_value_as_usize(bridge.result_dock_payload.get("max_total_bytes"))
            .unwrap_or(0);
    if max_total_bytes < total_result_bytes {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_BYTES_INVALID",
            "warning",
            "shell workspace bridge result dock byte capacity is smaller than the emitted result payload size",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("max_total_bytes", json!(max_total_bytes)),
                ("emitted_result_bytes", json!(total_result_bytes)),
            ],
        ));
        valid = false;
    }

    let expected_trace_log_keys: BTreeSet<(String, String)> = trace_entries
        .iter()
        .map(|trace| {
            (
                trace.cell_id.clone(),
                format!("{} execution trace", trace.cell_id),
            )
        })
        .collect();
    if trace_log_keys != expected_trace_log_keys {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_TRACE_ENTRY_MISMATCH",
            "warning",
            "shell workspace bridge trace entries do not match the frozen execution trace set",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "expected_trace_entries",
                    json!(expected_trace_log_keys
                        .into_iter()
                        .collect::<Vec<(String, String)>>()),
                ),
                (
                    "actual_trace_entries",
                    json!(trace_log_keys
                        .into_iter()
                        .collect::<Vec<(String, String)>>()),
                ),
            ],
        ));
        valid = false;
    }

    let expected_snapshot_ids: BTreeSet<String> = snapshot_entries
        .iter()
        .map(|snapshot| snapshot.snapshot_id.clone())
        .collect();
    if snapshot_result_ids != expected_snapshot_ids {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_SNAPSHOT_ENTRY_MISMATCH",
            "warning",
            "shell workspace bridge snapshot entries do not match the frozen variable snapshot set",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "expected_snapshot_ids",
                    json!(expected_snapshot_ids.into_iter().collect::<Vec<String>>()),
                ),
                (
                    "actual_snapshot_ids",
                    json!(snapshot_result_ids.into_iter().collect::<Vec<String>>()),
                ),
            ],
        ));
        valid = false;
    }

    if !session_report_found {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_SESSION_REPORT_MISSING",
            "warning",
            "shell workspace bridge does not expose the frozen workspace session result pack in the result dock",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "asset_path",
                    json!(sample_pack.workspace_result_pack.asset_path),
                ),
            ],
        ));
        valid = false;
    }

    if !recovery_report_found {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_RECOVERY_REPORT_MISSING",
            "warning",
            "shell workspace bridge does not expose the frozen recovery record in the result dock",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("asset_path", json!(recovery_record.asset_path)),
                ("record_id", json!(recovery_record.record_id)),
            ],
        ));
        valid = false;
    }

    let actual_open_document_count = open_documents.map_or(0, |entries| entries.len());
    let expected_open_document_count = 1 + session_object.attached_documents.len();
    if actual_open_document_count != expected_open_document_count {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_OPEN_DOCUMENT_COUNT_MISMATCH",
            "warning",
            "shell workspace bridge crash recovery payload does not carry the notebook and attached documents one-to-one",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                (
                    "expected_open_document_count",
                    json!(expected_open_document_count),
                ),
                ("actual_open_document_count", json!(actual_open_document_count)),
            ],
        ));
        valid = false;
    }

    let first_open_document = open_documents
        .and_then(|entries| entries.first())
        .and_then(Value::as_object);
    if hala_notebook_value_as_string(
        first_open_document.and_then(|document| document.get("file_path")),
    ) != Some(session_object.notebook_path.as_str())
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_NOTEBOOK_DOCUMENT_MISSING",
            "warning",
            "shell workspace bridge crash recovery payload does not start with the frozen notebook document",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("notebook_path", json!(session_object.notebook_path)),
            ],
        ));
        valid = false;
    }

    let unsaved_change_count = unsaved_changes.map_or(0, |entries| entries.len());
    if !recovery_record.clean_shutdown && unsaved_change_count == 0 {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_UNSAVED_CHANGE_MISSING",
            "warning",
            "shell workspace bridge recovery payload is missing autosave recovery data for an unclean shutdown sample",
            &[("sample_pack_id", json!(sample_pack.sample_pack_id))],
        ));
        valid = false;
    }

    if recovery_record.clean_shutdown && unsaved_change_count > 0 {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_UNSAVED_CHANGE_UNEXPECTED",
            "warning",
            "shell workspace bridge recovery payload carries unsaved changes even though the sample was marked clean shutdown",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("unsaved_change_count", json!(unsaved_change_count)),
            ],
        ));
        valid = false;
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_SHELL_BRIDGE_VALIDATED",
            "info",
            "shell workspace bridge covers the frozen notebook workspace, trace, snapshot, and recovery objects for desktop shell integration",
            &[
                ("sample_pack_id", json!(sample_pack.sample_pack_id)),
                ("trace_count", json!(expected_trace_count)),
                ("snapshot_count", json!(expected_snapshot_count)),
                ("result_entry_count", json!(actual_result_entry_count)),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: format!("shell_workspace_bridge.{}", sample_pack.sample_pack_id),
        valid,
        diagnostics,
    }
}

pub fn hala_notebook_validate_shell_workspace_bridge(
    sample_pack_id: &str,
) -> Option<HalaNotebookValidationReport> {
    let sample_pack = hala_notebook_sample_pack_by_id(sample_pack_id)?;
    Some(hala_notebook_validate_shell_workspace_bridge_for_sample(
        &sample_pack,
        None,
    ))
}

pub fn hala_notebook_validate_foundation_freeze_readiness_report(
    report: &crate::foundation::HalaNotebookFoundationFreezeReadinessReport,
) -> HalaNotebookValidationReport {
    let expected_report = crate::foundation::hala_notebook_foundation_freeze_readiness_report();
    let foundation_packet = crate::foundation::hala_notebook_foundation_packet();
    let mut diagnostics = Vec::new();
    let mut valid = true;

    if report.report_id != "foundation_freeze_readiness_report" {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ID_INVALID",
            "warning",
            "foundation freeze readiness report does not use the frozen report identifier",
            &[
                ("report_id", json!(report.report_id)),
                (
                    "expected_report_id",
                    json!("foundation_freeze_readiness_report"),
                ),
            ],
        ));
        valid = false;
    }

    if report.packet != crate::foundation::HALA_NOTEBOOK_FOUNDATION_PACKET {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PACKET_INVALID",
            "warning",
            "foundation freeze readiness report does not use the frozen notebook foundation packet id",
            &[
                ("packet", json!(report.packet)),
                (
                    "expected_packet",
                    json!(crate::foundation::HALA_NOTEBOOK_FOUNDATION_PACKET),
                ),
            ],
        ));
        valid = false;
    }

    if report.asset_path != expected_report.asset_path {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ASSET_PATH_INVALID",
            "warning",
            "foundation freeze readiness report does not use the frozen asset path",
            &[
                ("asset_path", json!(report.asset_path)),
                ("expected_asset_path", json!(expected_report.asset_path)),
            ],
        ));
        valid = false;
    }

    if report.current_stage != foundation_packet.stage {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_STAGE_MISMATCH",
            "warning",
            "foundation freeze readiness report stage does not match the frozen notebook stage",
            &[
                ("current_stage", json!(report.current_stage)),
                ("expected_stage", json!(foundation_packet.stage)),
            ],
        ));
        valid = false;
    }

    if report.foundation_ready != expected_report.foundation_ready {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FOUNDATION_READY_MISMATCH",
            "warning",
            "foundation freeze readiness report foundation_ready flag does not match the frozen notebook readiness state",
            &[
                ("foundation_ready", json!(report.foundation_ready)),
                (
                    "expected_foundation_ready",
                    json!(expected_report.foundation_ready),
                ),
            ],
        ));
        valid = false;
    }

    let expected_native_runtime_pending = !foundation_packet.surface_packet.native_library_loaded;
    if report.native_runtime_pending != expected_native_runtime_pending {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_NATIVE_RUNTIME_PENDING_MISMATCH",
            "warning",
            "foundation freeze readiness report native runtime status does not match the frozen notebook runtime state",
            &[
                (
                    "native_runtime_pending",
                    json!(report.native_runtime_pending),
                ),
                (
                    "expected_native_runtime_pending",
                    json!(expected_native_runtime_pending),
                ),
            ],
        ));
        valid = false;
    }

    if report.public_capabilities != foundation_packet.public_capabilities {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PUBLIC_CAPABILITY_MISMATCH",
            "warning",
            "foundation freeze readiness report public capabilities do not match the frozen notebook packet",
            &[
                ("public_capabilities", json!(report.public_capabilities)),
                (
                    "expected_public_capabilities",
                    json!(foundation_packet.public_capabilities),
                ),
            ],
        ));
        valid = false;
    }

    if report.internal_validation_only_capabilities
        != foundation_packet.internal_validation_only_capabilities
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_INTERNAL_CAPABILITY_MISMATCH",
            "warning",
            "foundation freeze readiness report internal-validation-only capabilities do not match the frozen notebook packet",
            &[
                (
                    "internal_validation_only_capabilities",
                    json!(report.internal_validation_only_capabilities),
                ),
                (
                    "expected_internal_validation_only_capabilities",
                    json!(foundation_packet.internal_validation_only_capabilities),
                ),
            ],
        ));
        valid = false;
    }

    if report.first_usable_blockers != expected_report.first_usable_blockers {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FIRST_USABLE_BLOCKER_MISMATCH",
            "warning",
            "foundation freeze readiness report first-usable blockers do not match the frozen notebook promotion blockers",
            &[
                ("first_usable_blockers", json!(report.first_usable_blockers)),
                (
                    "expected_first_usable_blockers",
                    json!(expected_report.first_usable_blockers),
                ),
            ],
        ));
        valid = false;
    }

    if report.ipynb_import_export_bridge_exit_condition
        != expected_report.ipynb_import_export_bridge_exit_condition
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_IPYNB_EXIT_CONDITION_MISMATCH",
            "warning",
            "foundation freeze readiness report ipynb bridge exit condition does not match the frozen notebook bridge contract",
            &[
                (
                    "ipynb_import_export_bridge_exit_condition",
                    json!(report.ipynb_import_export_bridge_exit_condition),
                ),
                (
                    "expected_ipynb_import_export_bridge_exit_condition",
                    json!(expected_report.ipynb_import_export_bridge_exit_condition),
                ),
            ],
        ));
        valid = false;
    }

    if report.reference_threshold_semantics != expected_report.reference_threshold_semantics {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_REFERENCE_THRESHOLD_MISMATCH",
            "warning",
            "foundation freeze readiness report reference threshold semantics do not match the frozen notebook references",
            &[
                (
                    "reference_threshold_semantics",
                    json!(report.reference_threshold_semantics),
                ),
                (
                    "expected_reference_threshold_semantics",
                    json!(expected_report.reference_threshold_semantics),
                ),
            ],
        ));
        valid = false;
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_VALIDATED",
            "info",
            "foundation freeze readiness report is synchronized with the frozen notebook foundation state",
            &[
                ("foundation_ready", json!(report.foundation_ready)),
                ("native_runtime_pending", json!(report.native_runtime_pending)),
                ("current_stage", json!(report.current_stage)),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: "foundation_freeze_readiness_report.interactive_notebook_kernel".to_owned(),
        valid,
        diagnostics,
    }
}

pub fn hala_notebook_validate_foundation_bundle(
    bundle: &HalaNotebookFoundationBundle,
) -> HalaNotebookValidationReport {
    let mut diagnostics = Vec::new();
    let mut valid = true;

    let workspace_validation = hala_notebook_validate_workspace_entry(&bundle.workspace_entry);
    diagnostics.extend(workspace_validation.diagnostics.clone());
    if !workspace_validation.valid {
        valid = false;
    }

    let expected_sample_ids: BTreeSet<String> = bundle
        .regression_samples
        .iter()
        .map(|sample_pack| sample_pack.sample_pack_id.clone())
        .collect();
    let actual_sample_ids: BTreeSet<String> = bundle.sample_acceptance.keys().cloned().collect();
    let bridge_sample_ids: BTreeSet<String> = bundle
        .shell_workspace_bridges
        .iter()
        .map(|bridge| bridge.sample_pack_id.clone())
        .collect();

    let missing_acceptance: Vec<String> = expected_sample_ids
        .difference(&actual_sample_ids)
        .cloned()
        .collect();
    if !missing_acceptance.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ACCEPTANCE_MISSING",
            "warning",
            "foundation bundle is missing acceptance evaluations for frozen notebook samples",
            &[("missing_sample_ids", json!(missing_acceptance))],
        ));
        valid = false;
    }

    let failing_acceptance: Vec<String> = bundle
        .sample_acceptance
        .iter()
        .filter_map(|(sample_pack_id, evaluation)| {
            if evaluation.passed {
                None
            } else {
                Some(sample_pack_id.clone())
            }
        })
        .collect();
    if !failing_acceptance.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ACCEPTANCE_FAILED",
            "warning",
            "foundation bundle acceptance evaluations contain failing frozen notebook samples",
            &[("failing_sample_ids", json!(failing_acceptance))],
        ));
        valid = false;
    }

    if bridge_sample_ids != expected_sample_ids {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_BRIDGE_MISMATCH",
            "warning",
            "foundation bundle shell workspace bridges do not cover the frozen regression samples one-to-one",
            &[
                (
                    "expected_sample_ids",
                    json!(expected_sample_ids.iter().cloned().collect::<Vec<String>>()),
                ),
                (
                    "bridge_sample_ids",
                    json!(bridge_sample_ids.iter().cloned().collect::<Vec<String>>()),
                ),
            ],
        ));
        valid = false;
    }

    let sample_pack_by_id: BTreeMap<String, HalaNotebookUsabilityInteractionRegressionSamplePack> =
        bundle
            .regression_samples
            .iter()
            .map(|sample_pack| (sample_pack.sample_pack_id.clone(), sample_pack.clone()))
            .collect();
    for bridge in &bundle.shell_workspace_bridges {
        if let Some(sample_pack) = sample_pack_by_id.get(&bridge.sample_pack_id) {
            let bridge_validation =
                hala_notebook_validate_shell_workspace_bridge_for_sample(sample_pack, Some(bridge));
            diagnostics.extend(bridge_validation.diagnostics);
            if !bridge_validation.valid {
                valid = false;
            }
        } else {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_FOUNDATION_BUNDLE_BRIDGE_SAMPLE_MISSING",
                "warning",
                "foundation bundle contains a shell workspace bridge that does not map to a frozen regression sample",
                &[("bridge_sample_pack_id", json!(bridge.sample_pack_id.clone()))],
            ));
            valid = false;
        }
    }

    if !bundle.asset_manifest.contains_key("foundation_bundle") {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose the bundle entry itself",
            &[(
                "manifest_keys",
                json!(bundle
                    .asset_manifest
                    .keys()
                    .cloned()
                    .collect::<Vec<String>>()),
            )],
        ));
        valid = false;
    }

    if !bundle
        .asset_manifest
        .contains_key("foundation_freeze_readiness_report")
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose the frozen notebook foundation freeze readiness report",
            &[(
                "manifest_keys",
                json!(bundle.asset_manifest.keys().cloned().collect::<Vec<String>>()),
            )],
        ));
        valid = false;
    }

    if !bundle
        .asset_manifest
        .contains_key("workspace_route_catalog")
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_ROUTE_CATALOG_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose the frozen notebook workspace route catalog",
            &[(
                "manifest_keys",
                json!(bundle.asset_manifest.keys().cloned().collect::<Vec<String>>()),
            )],
        ));
        valid = false;
    }

    if bundle.foundation_freeze_readiness_report.current_stage
        != bundle.workspace_entry.foundation_packet.stage
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_STAGE_MISMATCH",
            "warning",
            "foundation freeze readiness report stage does not match the frozen notebook foundation packet stage",
            &[
                (
                    "readiness_stage",
                    json!(bundle.foundation_freeze_readiness_report.current_stage),
                ),
                (
                    "foundation_stage",
                    json!(bundle.workspace_entry.foundation_packet.stage),
                ),
            ],
        ));
        valid = false;
    }

    if bundle
        .foundation_freeze_readiness_report
        .public_capabilities
        != bundle.workspace_entry.foundation_packet.public_capabilities
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_PUBLIC_CAPABILITY_MISMATCH",
            "warning",
            "foundation freeze readiness report public capabilities do not match the frozen notebook foundation packet",
            &[],
        ));
        valid = false;
    }

    if bundle
        .foundation_freeze_readiness_report
        .internal_validation_only_capabilities
        != bundle
            .workspace_entry
            .foundation_packet
            .internal_validation_only_capabilities
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_INTERNAL_CAPABILITY_MISMATCH",
            "warning",
            "foundation freeze readiness report internal-validation-only capabilities do not match the frozen notebook foundation packet",
            &[],
        ));
        valid = false;
    }

    let ipynb_bridge = bundle
        .workspace_entry
        .foundation_packet
        .external_bridges
        .iter()
        .find(|bridge| bridge.bridge_id == "ipynb_import_export_bridge");
    if ipynb_bridge.is_none() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_IPYNB_BRIDGE_MISSING",
            "warning",
            "foundation packet does not expose the ipynb import/export bridge required by the readiness report",
            &[],
        ));
        valid = false;
    } else if bundle
        .foundation_freeze_readiness_report
        .ipynb_import_export_bridge_exit_condition
        != ipynb_bridge.unwrap().exit_condition
    {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_BRIDGE_EXIT_MISMATCH",
            "warning",
            "foundation freeze readiness report ipynb bridge exit condition does not match the frozen bridge contract",
            &[],
        ));
        valid = false;
    }

    let missing_workspace_bundle_assets: Vec<String> = expected_sample_ids
        .iter()
        .map(|sample_pack_id| hala_notebook_workspace_bundle_asset_id(sample_pack_id))
        .filter(|asset_id| !bundle.asset_manifest.contains_key(asset_id))
        .collect();
    if !missing_workspace_bundle_assets.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_WORKSPACE_BUNDLE_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose standalone workspace bundles for every frozen regression sample",
            &[(
                "missing_workspace_bundle_assets",
                json!(missing_workspace_bundle_assets),
            )],
        ));
        valid = false;
    }

    let missing_bridge_assets: Vec<String> = expected_sample_ids
        .iter()
        .map(|sample_pack_id| hala_notebook_shell_bridge_asset_id(sample_pack_id))
        .filter(|asset_id| !bundle.asset_manifest.contains_key(asset_id))
        .collect();
    if !missing_bridge_assets.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_SHELL_BRIDGE_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose standalone shell workspace bridge assets for every frozen regression sample",
            &[("missing_bridge_assets", json!(missing_bridge_assets))],
        ));
        valid = false;
    }

    let missing_reference_ipynb_assets: Vec<String> = expected_sample_ids
        .iter()
        .map(|sample_pack_id| hala_notebook_reference_ipynb_asset_id(sample_pack_id))
        .filter(|asset_id| !bundle.asset_manifest.contains_key(asset_id))
        .collect();
    if !missing_reference_ipynb_assets.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_REFERENCE_IPYNB_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose standalone reference ipynb assets for every frozen regression sample",
            &[(
                "missing_reference_ipynb_assets",
                json!(missing_reference_ipynb_assets),
            )],
        ));
        valid = false;
    }

    let missing_workspace_result_pack_assets: Vec<String> = expected_sample_ids
        .iter()
        .map(|sample_pack_id| hala_notebook_workspace_result_pack_asset_id(sample_pack_id))
        .filter(|asset_id| !bundle.asset_manifest.contains_key(asset_id))
        .collect();
    if !missing_workspace_result_pack_assets.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_WORKSPACE_RESULT_PACK_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose standalone workspace session result object packs for every frozen regression sample",
            &[(
                "missing_workspace_result_pack_assets",
                json!(missing_workspace_result_pack_assets),
            )],
        ));
        valid = false;
    }

    let missing_recovery_cache_pack_assets: Vec<String> = expected_sample_ids
        .iter()
        .map(|sample_pack_id| hala_notebook_recovery_cache_pack_asset_id(sample_pack_id))
        .filter(|asset_id| !bundle.asset_manifest.contains_key(asset_id))
        .collect();
    if !missing_recovery_cache_pack_assets.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_RECOVERY_CACHE_PACK_ASSET_MISSING",
            "warning",
            "foundation bundle asset manifest does not expose standalone execution recovery cache packs for every frozen regression sample",
            &[(
                "missing_recovery_cache_pack_assets",
                json!(missing_recovery_cache_pack_assets),
            )],
        ));
        valid = false;
    }

    let foundation_stage_deliverables: Vec<&HalaNotebookStageDeliverable> = bundle
        .stage_deliverables
        .iter()
        .filter(|deliverable| {
            deliverable.stage == crate::foundation::HalaNotebookStage::FoundationFrozen
        })
        .collect();
    let foundation_categories: BTreeSet<String> = foundation_stage_deliverables
        .iter()
        .map(|deliverable| deliverable.category.clone())
        .collect();
    let missing_categories: Vec<String> = HALA_NOTEBOOK_REQUIRED_STAGE_DELIVERABLE_CATEGORIES
        .iter()
        .filter_map(|category| {
            if foundation_categories.contains(*category) {
                None
            } else {
                Some((*category).to_owned())
            }
        })
        .collect();
    if !missing_categories.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_CATEGORY_MISSING",
            "warning",
            "foundation bundle stage deliverables do not cover every frozen-stage delivery category",
            &[
                ("missing_categories", json!(missing_categories)),
                (
                    "present_categories",
                    json!(foundation_categories.iter().cloned().collect::<Vec<String>>()),
                ),
            ],
        ));
        valid = false;
    }

    let asset_index = hala_notebook_foundation_bundle_asset_index(bundle);
    let unresolved_stage_deliverables: Vec<Value> = foundation_stage_deliverables
        .iter()
        .filter_map(|deliverable| {
            if hala_notebook_stage_deliverable_asset_resolved(bundle, &asset_index, deliverable) {
                None
            } else {
                Some(json!({
                    "deliverable_id": deliverable.deliverable_id,
                    "category": deliverable.category,
                    "asset_path": deliverable.asset_path,
                }))
            }
        })
        .collect();
    if !unresolved_stage_deliverables.is_empty() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_ASSET_UNRESOLVED",
            "warning",
            "foundation bundle stage deliverables are not backed by frozen assets or shared foundation routes",
            &[(
                "unresolved_stage_deliverables",
                Value::Array(unresolved_stage_deliverables),
            )],
        ));
        valid = false;
    }

    if bundle.foundation_freeze_readiness_report.foundation_ready != valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_READINESS_FLAG_MISMATCH",
            "warning",
            "foundation freeze readiness report foundation_ready flag does not match bundle validation",
            &[
                (
                    "report_foundation_ready",
                    json!(bundle.foundation_freeze_readiness_report.foundation_ready),
                ),
                ("bundle_valid", json!(valid)),
            ],
        ));
        valid = false;
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_FOUNDATION_BUNDLE_VALIDATED",
            "info",
            "foundation bundle aligns workspace entry, acceptance, and shell bridge payloads for the frozen notebook surface",
            &[
                ("regression_sample_count", json!(expected_sample_ids.len())),
                ("shell_bridge_count", json!(bundle.shell_workspace_bridges.len())),
                ("manifest_entry_count", json!(bundle.asset_manifest.len())),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: "foundation_bundle.interactive_notebook_kernel".to_owned(),
        valid,
        diagnostics,
    }
}

fn hala_notebook_parse_embedded_json<T>(json: &str, asset_name: &str) -> T
where
    T: DeserializeOwned,
{
    serde_json::from_str(json)
        .unwrap_or_else(|error| panic!("invalid notebook asset {}: {}", asset_name, error))
}

fn hala_notebook_workspace_bundle_asset_json(sample_pack_id: &str) -> Option<&'static str> {
    match sample_pack_id {
        "notebook-kernel-teaching-sample" => Some(HALA_NOTEBOOK_TEACHING_WORKSPACE_BUNDLE_JSON),
        "script-engineering-reproduction-experiment" => {
            Some(HALA_NOTEBOOK_RESEARCH_WORKSPACE_BUNDLE_JSON)
        }
        "interactive-usability-regression-pack" => {
            Some(HALA_NOTEBOOK_REGRESSION_WORKSPACE_BUNDLE_JSON)
        }
        _ => None,
    }
}

fn hala_notebook_workspace_result_pack_asset_json(sample_pack_id: &str) -> Option<&'static str> {
    match sample_pack_id {
        "notebook-kernel-teaching-sample" => {
            Some(HALA_NOTEBOOK_TEACHING_WORKSPACE_RESULT_PACK_JSON)
        }
        "script-engineering-reproduction-experiment" => {
            Some(HALA_NOTEBOOK_RESEARCH_WORKSPACE_RESULT_PACK_JSON)
        }
        "interactive-usability-regression-pack" => {
            Some(HALA_NOTEBOOK_REGRESSION_WORKSPACE_RESULT_PACK_JSON)
        }
        _ => None,
    }
}

fn hala_notebook_recovery_cache_pack_asset_json(sample_pack_id: &str) -> Option<&'static str> {
    match sample_pack_id {
        "notebook-kernel-teaching-sample" => Some(HALA_NOTEBOOK_TEACHING_RECOVERY_CACHE_PACK_JSON),
        "script-engineering-reproduction-experiment" => {
            Some(HALA_NOTEBOOK_RESEARCH_RECOVERY_CACHE_PACK_JSON)
        }
        "interactive-usability-regression-pack" => {
            Some(HALA_NOTEBOOK_REGRESSION_RECOVERY_CACHE_PACK_JSON)
        }
        _ => None,
    }
}

fn hala_notebook_shell_workspace_bridge_asset_json(sample_pack_id: &str) -> Option<&'static str> {
    match sample_pack_id {
        "notebook-kernel-teaching-sample" => Some(HALA_NOTEBOOK_TEACHING_SHELL_BRIDGE_JSON),
        "script-engineering-reproduction-experiment" => {
            Some(HALA_NOTEBOOK_RESEARCH_SHELL_BRIDGE_JSON)
        }
        "interactive-usability-regression-pack" => Some(HALA_NOTEBOOK_REGRESSION_SHELL_BRIDGE_JSON),
        _ => None,
    }
}

fn hala_notebook_normalize_asset_lookup_key(asset_id_or_path: &str) -> String {
    let mut normalized = asset_id_or_path.replace('\\', "/");
    while let Some(stripped) = normalized.strip_prefix("./") {
        normalized = stripped.to_owned();
    }
    normalized
}

fn hala_notebook_asset_text(asset_id_or_path: &str) -> Option<&'static str> {
    let normalized = hala_notebook_normalize_asset_lookup_key(asset_id_or_path);
    HALA_NOTEBOOK_RESOURCE_ASSETS
        .iter()
        .find(|(asset_id, relative_path, _)| {
            *asset_id == normalized || *relative_path == normalized
        })
        .map(|(_, _, payload)| *payload)
}

fn hala_notebook_write_text_asset<P: AsRef<Path>>(path: P, payload: &str) -> io::Result<PathBuf> {
    let output_path = path.as_ref();
    if let Some(parent) = output_path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(output_path, payload)?;
    Ok(output_path.to_path_buf())
}

fn hala_notebook_json_value<T>(value: &T) -> Value
where
    T: Serialize,
{
    serde_json::to_value(value).expect("notebook manifest serialization should succeed")
}

pub fn hala_notebook_foundation_bundle() -> HalaNotebookFoundationBundle {
    hala_notebook_parse_embedded_json(
        HALA_NOTEBOOK_FOUNDATION_BUNDLE_JSON,
        "foundation_bundle.json",
    )
}

pub fn hala_notebook_foundation_manifest() -> BTreeMap<String, Value> {
    let foundation_bundle = hala_notebook_foundation_bundle();
    let foundation_packet = &foundation_bundle.foundation_packet;
    let workspace_entry = &foundation_bundle.workspace_entry;
    let route_catalog = &workspace_entry.route_catalog;
    let asset_manifest = foundation_bundle.asset_manifest.clone();
    let asset_paths = asset_manifest
        .values()
        .map(|relative_path| Value::String(format!("rsrc/hala-notebook/{}", relative_path)))
        .collect::<Vec<_>>();

    let mut manifest = BTreeMap::new();
    manifest.insert(
        "packet".to_owned(),
        Value::String(foundation_packet.packet.clone()),
    );
    manifest.insert(
        "stage".to_owned(),
        hala_notebook_json_value(&foundation_packet.stage),
    );
    manifest.insert(
        "version_semantics".to_owned(),
        Value::String(foundation_packet.version_semantics.clone()),
    );
    manifest.insert(
        "surface_packet".to_owned(),
        hala_notebook_json_value(&foundation_packet.surface_packet),
    );
    manifest.insert(
        "foundation_packet".to_owned(),
        hala_notebook_json_value(foundation_packet),
    );
    manifest.insert(
        "foundation_bundle".to_owned(),
        hala_notebook_json_value(&foundation_bundle),
    );
    manifest.insert(
        "foundation_freeze_readiness_report".to_owned(),
        hala_notebook_json_value(&foundation_bundle.foundation_freeze_readiness_report),
    );
    manifest.insert(
        "workspace_entry".to_owned(),
        hala_notebook_json_value(workspace_entry),
    );
    manifest.insert(
        "workspace_entry_id".to_owned(),
        Value::String(workspace_entry.entry_id.clone()),
    );
    manifest.insert(
        "workspace_routes".to_owned(),
        hala_notebook_json_value(&route_catalog.routes),
    );
    manifest.insert(
        "route_catalog".to_owned(),
        hala_notebook_json_value(route_catalog),
    );
    manifest.insert(
        "minimum_integration_set_complete".to_owned(),
        Value::Bool(workspace_entry.minimum_integration_set_complete),
    );
    manifest.insert(
        "workspace_bundle_names".to_owned(),
        hala_notebook_json_value(&hala_notebook_workspace_bundle_names()),
    );
    manifest.insert(
        "asset_manifest".to_owned(),
        hala_notebook_json_value(&asset_manifest),
    );
    manifest.insert("asset_paths".to_owned(), Value::Array(asset_paths));
    manifest.insert(
        "frozen_objects".to_owned(),
        hala_notebook_json_value(&foundation_packet.frozen_objects),
    );
    manifest.insert(
        "public_capabilities".to_owned(),
        hala_notebook_json_value(&foundation_packet.public_capabilities),
    );
    manifest.insert(
        "internal_validation_capabilities".to_owned(),
        hala_notebook_json_value(&foundation_packet.internal_validation_capabilities),
    );
    manifest.insert(
        "internal_validation_only_capabilities".to_owned(),
        hala_notebook_json_value(&foundation_packet.internal_validation_only_capabilities),
    );
    manifest.insert(
        "capability_contracts".to_owned(),
        hala_notebook_json_value(&foundation_packet.capability_contracts),
    );
    manifest.insert(
        "workflow_service_bindings".to_owned(),
        hala_notebook_json_value(&foundation_packet.workflow_service_bindings),
    );
    manifest.insert(
        "shared_foundation_alignment".to_owned(),
        hala_notebook_json_value(&foundation_packet.shared_foundation_alignment),
    );
    manifest.insert(
        "formal_objects".to_owned(),
        hala_notebook_json_value(&foundation_packet.formal_objects),
    );
    manifest.insert(
        "formal_asset_packs".to_owned(),
        hala_notebook_json_value(&foundation_packet.formal_asset_packs),
    );
    manifest.insert(
        "workflows".to_owned(),
        hala_notebook_json_value(&foundation_packet.workflows),
    );
    manifest.insert(
        "acceptance_gates".to_owned(),
        hala_notebook_json_value(&foundation_packet.acceptance_gates),
    );
    manifest.insert(
        "template_assets".to_owned(),
        hala_notebook_json_value(&foundation_packet.template_assets),
    );
    manifest.insert(
        "stage_deliverables".to_owned(),
        hala_notebook_json_value(&foundation_packet.stage_deliverables),
    );
    manifest.insert(
        "external_bridges".to_owned(),
        hala_notebook_json_value(&foundation_packet.external_bridges),
    );
    manifest.insert(
        "runtime_alignment".to_owned(),
        hala_notebook_json_value(&foundation_packet.runtime_alignment),
    );
    manifest.insert(
        "integration_targets".to_owned(),
        hala_notebook_json_value(&foundation_packet.integration_targets),
    );
    manifest.insert(
        "reference_profiles".to_owned(),
        hala_notebook_json_value(&foundation_packet.reference_profiles),
    );
    manifest.insert(
        "diagnostic_tags".to_owned(),
        hala_notebook_json_value(&foundation_packet.diagnostic_tags),
    );
    manifest.insert(
        "hardware_promotion_evaluation".to_owned(),
        hala_notebook_json_value(&foundation_bundle.hardware_promotion_evaluation),
    );
    manifest.insert(
        "regression_samples".to_owned(),
        hala_notebook_json_value(&foundation_bundle.regression_samples),
    );
    manifest.insert(
        "sample_acceptance".to_owned(),
        hala_notebook_json_value(&foundation_bundle.sample_acceptance),
    );
    manifest.insert(
        "shell_workspace_bridges".to_owned(),
        hala_notebook_json_value(&foundation_bundle.shell_workspace_bridges),
    );
    manifest.insert(
        "validation".to_owned(),
        hala_notebook_json_value(&foundation_bundle.validation),
    );
    manifest
}

pub fn hala_notebook_foundation_validation() -> HalaNotebookValidationReport {
    hala_notebook_validate_foundation_bundle(&hala_notebook_foundation_bundle())
}

pub fn hala_notebook_asset_manifest() -> BTreeMap<String, String> {
    hala_notebook_foundation_bundle().asset_manifest
}

pub fn hala_notebook_asset_manifest_json() -> String {
    serde_json::to_string_pretty(&hala_notebook_asset_manifest())
        .expect("notebook asset manifest serialization should succeed")
}

pub fn hala_notebook_workspace_bundle_names() -> Vec<String> {
    vec![
        "notebook-kernel-teaching-sample".to_string(),
        "script-engineering-reproduction-experiment".to_string(),
        "interactive-usability-regression-pack".to_string(),
    ]
}

pub fn hala_notebook_workspace_bundle_json(sample_pack_id: &str) -> Option<String> {
    hala_notebook_workspace_bundle_asset_json(sample_pack_id).map(|json| json.to_string())
}

pub fn hala_notebook_workspace_session_result_object_pack_json(
    sample_pack_id: &str,
) -> Option<String> {
    hala_notebook_workspace_result_pack_asset_json(sample_pack_id).map(|json| json.to_string())
}

pub fn hala_notebook_execution_recovery_cache_pack_json(sample_pack_id: &str) -> Option<String> {
    hala_notebook_recovery_cache_pack_asset_json(sample_pack_id).map(|json| json.to_string())
}

pub fn hala_notebook_workspace_bundle(sample_pack_id: &str) -> Option<HalaNotebookWorkspaceBundle> {
    hala_notebook_workspace_bundle_asset_json(sample_pack_id).map(|json| {
        hala_notebook_parse_embedded_json(
            json,
            match sample_pack_id {
                "notebook-kernel-teaching-sample" => {
                    "workspace_bundles/notebook-kernel-teaching-sample.json"
                }
                "script-engineering-reproduction-experiment" => {
                    "workspace_bundles/script-engineering-reproduction-experiment.json"
                }
                "interactive-usability-regression-pack" => {
                    "workspace_bundles/interactive-usability-regression-pack.json"
                }
                _ => "workspace_bundle",
            },
        )
    })
}

pub fn hala_notebook_workspace_bundles() -> BTreeMap<String, String> {
    let mut bundles = BTreeMap::new();
    for sample_pack_id in hala_notebook_workspace_bundle_names() {
        if let Some(bundle_json) = hala_notebook_workspace_bundle_json(&sample_pack_id) {
            bundles.insert(sample_pack_id, bundle_json);
        }
    }
    bundles
}

pub fn hala_notebook_shell_workspace_bridges() -> Vec<HalaNotebookShellWorkspaceBridge> {
    hala_notebook_foundation_bundle().shell_workspace_bridges
}

pub fn hala_notebook_shell_workspace_bridge(
    sample_pack_id: &str,
) -> Option<HalaNotebookShellWorkspaceBridge> {
    if let Some(json) = hala_notebook_shell_workspace_bridge_asset_json(sample_pack_id) {
        return Some(hala_notebook_parse_embedded_json(
            json,
            match sample_pack_id {
                "notebook-kernel-teaching-sample" => {
                    "shell_workspace_bridges/notebook-kernel-teaching-sample.json"
                }
                "script-engineering-reproduction-experiment" => {
                    "shell_workspace_bridges/script-engineering-reproduction-experiment.json"
                }
                "interactive-usability-regression-pack" => {
                    "shell_workspace_bridges/interactive-usability-regression-pack.json"
                }
                _ => "shell_workspace_bridge",
            },
        ));
    }
    hala_notebook_workspace_bundle(sample_pack_id).map(|bundle| bundle.shell_workspace_bridge)
}

pub fn hala_notebook_shell_workspace_bridge_json(sample_pack_id: &str) -> Option<String> {
    hala_notebook_shell_workspace_bridge_asset_json(sample_pack_id).map(|json| json.to_string())
}

pub fn hala_notebook_sample_validation(
    sample_pack_id: &str,
) -> Option<HalaNotebookValidationReport> {
    hala_notebook_workspace_bundle(sample_pack_id).map(|bundle| bundle.sample_validation)
}

pub fn hala_notebook_sample_acceptance(
    sample_pack_id: &str,
) -> Option<HalaNotebookAcceptanceEvaluation> {
    hala_notebook_workspace_bundle(sample_pack_id).map(|bundle| bundle.sample_acceptance)
}

pub fn hala_notebook_list_formal_assets() -> Vec<String> {
    let manifest = hala_notebook_asset_manifest();
    manifest.keys().cloned().collect()
}

pub fn hala_notebook_load_formal_asset(asset_id_or_path: &str) -> Option<Value> {
    if let Some(text) = hala_notebook_asset_text(asset_id_or_path) {
        return serde_json::from_str(text).ok();
    }
    if let Some(value) = hala_notebook_formal_object_value(asset_id_or_path) {
        return Some(value);
    }

    let path = Path::new(asset_id_or_path);
    let text = fs::read_to_string(path).ok()?;
    serde_json::from_str(&text).ok()
}

fn hala_notebook_formal_asset_type_from_asset_id(
    asset_id: &str,
) -> Option<HalaNotebookTopLevelAssetType> {
    match asset_id {
        "asset_manifest" => Some(HalaNotebookTopLevelAssetType::AssetManifest),
        _ if asset_id.starts_with("reference_ipynb:") => {
            Some(HalaNotebookTopLevelAssetType::ReferenceNotebook)
        }
        "foundation_packet" => Some(HalaNotebookTopLevelAssetType::FoundationPacket),
        "foundation_bundle" => Some(HalaNotebookTopLevelAssetType::FoundationBundle),
        "foundation_freeze_readiness_report" => {
            Some(HalaNotebookTopLevelAssetType::FoundationFreezeReadinessReport)
        }
        "workspace_entry" | "desktop_shell.workspace/notebook_workspace_entry" => {
            Some(HalaNotebookTopLevelAssetType::WorkspaceEntry)
        }
        "workspace_route_catalog" | "desktop_shell.workspace/notebook_workspace_routes" => {
            Some(HalaNotebookTopLevelAssetType::WorkspaceRouteCatalog)
        }
        "notebook_kernel_teaching_sample"
        | "script_engineering_reproduction_experiment"
        | "interactive_usability_regression_pack" => {
            Some(HalaNotebookTopLevelAssetType::SamplePack)
        }
        "hardware_promotion_evaluation" => {
            Some(HalaNotebookTopLevelAssetType::HardwarePromotionEvaluation)
        }
        _ if asset_id.starts_with("workspace_bundle:") => {
            Some(HalaNotebookTopLevelAssetType::WorkspaceBundle)
        }
        _ if asset_id.starts_with("workspace_session_result_object_pack:") => {
            Some(HalaNotebookTopLevelAssetType::WorkspaceSessionResultObjectPack)
        }
        _ if asset_id.starts_with("execution_recovery_cache_pack:") => {
            Some(HalaNotebookTopLevelAssetType::ExecutionRecoveryCachePack)
        }
        _ if asset_id.starts_with("notebook_session_object:") => {
            Some(HalaNotebookTopLevelAssetType::NotebookSessionObject)
        }
        _ if asset_id.starts_with("cell_execution_trace:") => {
            Some(HalaNotebookTopLevelAssetType::CellExecutionTrace)
        }
        _ if asset_id.starts_with("variable_snapshot:") => {
            Some(HalaNotebookTopLevelAssetType::VariableSnapshot)
        }
        _ if asset_id.starts_with("recovery_record:") => {
            Some(HalaNotebookTopLevelAssetType::RecoveryRecord)
        }
        _ if asset_id.starts_with("shell_workspace_bridge:") => {
            Some(HalaNotebookTopLevelAssetType::ShellWorkspaceBridge)
        }
        _ => None,
    }
}

fn hala_notebook_formal_asset_type_from_hint(
    asset_id_or_path: &str,
) -> Option<HalaNotebookTopLevelAssetType> {
    let normalized = asset_id_or_path.replace('\\', "/");
    if let Some(asset_type) = hala_notebook_formal_asset_type_from_asset_id(&normalized) {
        return Some(asset_type);
    }

    HALA_NOTEBOOK_RESOURCE_ASSETS
        .iter()
        .find_map(|(asset_id, relative_path, _)| {
            if normalized == *relative_path || normalized.ends_with(relative_path) {
                hala_notebook_formal_asset_type_from_asset_id(asset_id)
            } else {
                None
            }
        })
}

fn hala_notebook_value_has_keys(object: &serde_json::Map<String, Value>, keys: &[&str]) -> bool {
    keys.iter().all(|key| object.contains_key(*key))
}

fn hala_notebook_formal_asset_type_from_value(
    value: &Value,
    asset_id_or_path: Option<&str>,
) -> Option<HalaNotebookTopLevelAssetType> {
    if let Some(asset_type) = asset_id_or_path.and_then(hala_notebook_formal_asset_type_from_hint) {
        return Some(asset_type);
    }

    let object = value.as_object()?;
    if hala_notebook_value_has_keys(object, &["metadata", "cells", "nbformat", "nbformat_minor"]) {
        return Some(HalaNotebookTopLevelAssetType::ReferenceNotebook);
    }
    if object.values().all(Value::is_string)
        && hala_notebook_value_has_keys(
            object,
            &[
                "foundation_bundle",
                "workspace_entry",
                "workspace_route_catalog",
            ],
        )
    {
        return Some(HalaNotebookTopLevelAssetType::AssetManifest);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "current_stage",
            "foundation_ready",
            "native_runtime_pending",
            "public_capabilities",
            "first_usable_blockers",
            "ipynb_import_export_bridge_exit_condition",
            "reference_threshold_semantics",
            "diagnostics",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::FoundationFreezeReadinessReport);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "packet",
            "foundation_packet",
            "workspace_entry",
            "shell_workspace_bridges",
            "validation",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::FoundationBundle);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "workspace_entry",
            "foundation_packet",
            "shell_workspace_bridge",
            "sample_validation",
            "sample_acceptance",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::WorkspaceBundle);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "catalog_id",
            "routes",
            "registry_bindings",
            "has_minimum_integration_set",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::WorkspaceRouteCatalog);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "session_object",
            "execution_traces",
            "variable_snapshots",
            "workflow_outputs",
            "diagnostics",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::WorkspaceSessionResultObjectPack);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "session_id",
            "execution_traces",
            "variable_snapshots",
            "recovery_record",
            "debug_profile_id",
            "diagnostics",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::ExecutionRecoveryCachePack);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "session_id",
            "notebook_path",
            "kernel_name",
            "kernel_language",
            "execution_profile_id",
            "debug_profile_id",
            "cell_order",
            "workspace_targets",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::NotebookSessionObject);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "session_id",
            "cell_id",
            "execution_index",
            "runtime_status",
            "error_domain",
            "started_at_ns",
            "finished_at_ns",
            "duration_ms",
            "input_summary",
            "referenced_snapshot_ids",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::CellExecutionTrace);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "session_id",
            "snapshot_id",
            "variable_name",
            "runtime_status",
            "storage_kind",
            "shape",
            "dtype",
            "preview",
            "descriptor",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::VariableSnapshot);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "schema_version",
            "version_tag",
            "record_id",
            "session_id",
            "resume_token",
            "trigger",
            "runtime_status",
            "error_domain",
            "restored_cell_ids",
            "snapshot_ids",
            "clean_shutdown",
            "cache_asset_path",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::RecoveryRecord);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "workspace_session_payload",
            "active_context_payload",
            "layout_payload",
            "result_dock_payload",
            "crash_recovery_snapshot_payload",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::ShellWorkspaceBridge);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "entry_id",
            "foundation_packet",
            "regression_samples",
            "hardware_promotion_evaluation",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::WorkspaceEntry);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "packet",
            "stage",
            "promotion_candidates",
            "runtime_alignment",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::HardwarePromotionEvaluation);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "packet",
            "stage",
            "surface_packet",
            "frozen_objects",
            "diagnostics",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::FoundationPacket);
    }
    if hala_notebook_value_has_keys(
        object,
        &[
            "sample_pack_id",
            "workspace_result_pack",
            "recovery_cache_pack",
        ],
    ) {
        return Some(HalaNotebookTopLevelAssetType::SamplePack);
    }
    None
}

fn hala_notebook_deserialize_formal_asset<T>(value: Value) -> Option<T>
where
    T: DeserializeOwned,
{
    serde_json::from_value(value).ok()
}

pub fn hala_notebook_formal_asset_from_value(
    value: Value,
    asset_id_or_path: Option<&str>,
) -> Option<HalaNotebookFormalAsset> {
    let asset_type = hala_notebook_formal_asset_type_from_value(&value, asset_id_or_path)?;
    match asset_type {
        HalaNotebookTopLevelAssetType::ReferenceNotebook => {
            Some(HalaNotebookFormalAsset::ReferenceNotebook(value))
        }
        HalaNotebookTopLevelAssetType::AssetManifest => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::AssetManifest)
        }
        HalaNotebookTopLevelAssetType::FoundationPacket => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::FoundationPacket)
        }
        HalaNotebookTopLevelAssetType::FoundationBundle => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::FoundationBundle)
        }
        HalaNotebookTopLevelAssetType::FoundationFreezeReadinessReport => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::FoundationFreezeReadinessReport)
        }
        HalaNotebookTopLevelAssetType::WorkspaceEntry => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::WorkspaceEntry)
        }
        HalaNotebookTopLevelAssetType::WorkspaceRouteCatalog => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::WorkspaceRouteCatalog)
        }
        HalaNotebookTopLevelAssetType::SamplePack => {
            hala_notebook_deserialize_formal_asset(value).map(HalaNotebookFormalAsset::SamplePack)
        }
        HalaNotebookTopLevelAssetType::HardwarePromotionEvaluation => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::HardwarePromotionEvaluation)
        }
        HalaNotebookTopLevelAssetType::WorkspaceSessionResultObjectPack => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::WorkspaceSessionResultObjectPack)
        }
        HalaNotebookTopLevelAssetType::ExecutionRecoveryCachePack => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::ExecutionRecoveryCachePack)
        }
        HalaNotebookTopLevelAssetType::NotebookSessionObject => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::NotebookSessionObject)
        }
        HalaNotebookTopLevelAssetType::CellExecutionTrace => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::CellExecutionTrace)
        }
        HalaNotebookTopLevelAssetType::VariableSnapshot => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::VariableSnapshot)
        }
        HalaNotebookTopLevelAssetType::RecoveryRecord => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::RecoveryRecord)
        }
        HalaNotebookTopLevelAssetType::ShellWorkspaceBridge => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::ShellWorkspaceBridge)
        }
        HalaNotebookTopLevelAssetType::WorkspaceBundle => {
            hala_notebook_deserialize_formal_asset(value)
                .map(HalaNotebookFormalAsset::WorkspaceBundle)
        }
    }
}

pub fn hala_notebook_load_typed_formal_asset(
    asset_id_or_path: &str,
) -> Option<HalaNotebookFormalAsset> {
    let value = hala_notebook_load_formal_asset(asset_id_or_path)?;
    hala_notebook_formal_asset_from_value(value, Some(asset_id_or_path))
}

pub fn hala_notebook_pack_to_json<T>(value: &T) -> String
where
    T: Serialize,
{
    serde_json::to_string_pretty(value).expect("notebook asset serialization should succeed")
}

pub fn hala_notebook_write_asset<P, T>(path: P, value: &T) -> io::Result<PathBuf>
where
    P: AsRef<Path>,
    T: Serialize,
{
    hala_notebook_write_text_asset(path, &hala_notebook_pack_to_json(value))
}

pub fn hala_notebook_write_workspace_bundles<P: AsRef<Path>>(root: P) -> io::Result<Vec<PathBuf>> {
    let root = root.as_ref();
    let mut written = Vec::new();
    for sample_pack_id in hala_notebook_workspace_bundle_names() {
        if let Some(payload) = hala_notebook_workspace_bundle_json(&sample_pack_id) {
            written.push(hala_notebook_write_text_asset(
                root.join(format!("workspace_bundles/{}.json", sample_pack_id)),
                &payload,
            )?);
        }
    }
    Ok(written)
}

pub fn hala_notebook_write_workspace_session_result_object_packs<P: AsRef<Path>>(
    root: P,
) -> io::Result<Vec<PathBuf>> {
    let root = root.as_ref();
    let mut written = Vec::new();
    for sample_pack_id in hala_notebook_workspace_bundle_names() {
        if let Some(payload) =
            hala_notebook_workspace_session_result_object_pack_json(&sample_pack_id)
        {
            written.push(hala_notebook_write_text_asset(
                root.join(format!(
                    "workspace_session_result_packs/{}.json",
                    sample_pack_id
                )),
                &payload,
            )?);
        }
    }
    Ok(written)
}

pub fn hala_notebook_write_execution_recovery_cache_packs<P: AsRef<Path>>(
    root: P,
) -> io::Result<Vec<PathBuf>> {
    let root = root.as_ref();
    let mut written = Vec::new();
    for sample_pack_id in hala_notebook_workspace_bundle_names() {
        if let Some(payload) = hala_notebook_execution_recovery_cache_pack_json(&sample_pack_id) {
            written.push(hala_notebook_write_text_asset(
                root.join(format!(
                    "execution_recovery_cache_packs/{}.json",
                    sample_pack_id
                )),
                &payload,
            )?);
        }
    }
    Ok(written)
}

pub fn hala_notebook_write_shell_workspace_bridges<P: AsRef<Path>>(
    root: P,
) -> io::Result<Vec<PathBuf>> {
    let root = root.as_ref();
    let mut written = Vec::new();
    for sample_pack_id in hala_notebook_workspace_bundle_names() {
        if let Some(payload) = hala_notebook_shell_workspace_bridge_json(&sample_pack_id) {
            written.push(hala_notebook_write_text_asset(
                root.join(format!("shell_workspace_bridges/{}.json", sample_pack_id)),
                &payload,
            )?);
        }
    }
    Ok(written)
}

pub fn hala_notebook_write_workspace_entry_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<(PathBuf, PathBuf)> {
    let root = root.as_ref();
    let workspace_entry_path = hala_notebook_write_text_asset(
        root.join("workspace_entry/notebook_workspace_entry.json"),
        HALA_NOTEBOOK_WORKSPACE_ENTRY_JSON,
    )?;
    let workspace_route_catalog_path = hala_notebook_write_text_asset(
        root.join("workspace_entry/notebook_workspace_routes.json"),
        HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_JSON,
    )?;
    Ok((workspace_entry_path, workspace_route_catalog_path))
}

pub fn hala_notebook_write_foundation_assets<P: AsRef<Path>>(root: P) -> io::Result<Vec<PathBuf>> {
    let root = root.as_ref();
    let mut written = Vec::new();
    for (asset_id, relative_path, payload) in HALA_NOTEBOOK_RESOURCE_ASSETS {
        let output_payload = if asset_id == "asset_manifest" {
            hala_notebook_asset_manifest_json()
        } else {
            payload.to_owned()
        };
        written.push(hala_notebook_write_text_asset(
            root.join(relative_path),
            &output_payload,
        )?);
    }
    Ok(written)
}

pub fn hala_notebook_archive_workspace<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for (asset_id, relative_path, payload) in HALA_NOTEBOOK_RESOURCE_ASSETS {
        let output_payload = if asset_id == "asset_manifest" {
            hala_notebook_asset_manifest_json()
        } else {
            payload.to_owned()
        };
        let output_path =
            hala_notebook_write_text_asset(root.join(relative_path), &output_payload)?;
        written.insert(asset_id.to_string(), output_path.display().to_string());
    }

    Ok(written)
}

pub fn hala_notebook_validate_archived_workspace<P: AsRef<Path>>(
    root: P,
) -> HalaNotebookValidationReport {
    let root = root.as_ref();
    let mut diagnostics = Vec::new();
    let mut valid = true;
    let expected_manifest = hala_notebook_asset_manifest();
    let manifest_path = root.join("asset_manifest.json");

    if !root.exists() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_ARCHIVE_ROOT_MISSING",
            "warning",
            "archived notebook workspace root does not exist",
            &[("root", json!(root.display().to_string()))],
        ));
        return HalaNotebookValidationReport {
            validation_id: "archived_workspace.interactive_notebook_kernel".to_owned(),
            valid: false,
            diagnostics,
        };
    }

    if !root.is_dir() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_ARCHIVE_ROOT_INVALID",
            "warning",
            "archived notebook workspace root must be a directory",
            &[("root", json!(root.display().to_string()))],
        ));
        return HalaNotebookValidationReport {
            validation_id: "archived_workspace.interactive_notebook_kernel".to_owned(),
            valid: false,
            diagnostics,
        };
    }

    let _manifest_mapping = if !manifest_path.exists() {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISSING",
            "warning",
            "archived notebook workspace is missing the formal asset manifest",
            &[("expected_path", json!(manifest_path.display().to_string()))],
        ));
        valid = false;
        BTreeMap::new()
    } else {
        let manifest_path_string = manifest_path.display().to_string();
        match hala_notebook_load_typed_formal_asset(&manifest_path_string) {
            Some(HalaNotebookFormalAsset::AssetManifest(manifest_mapping)) => {
                let missing_manifest_entries = expected_manifest
                    .keys()
                    .filter(|asset_id| !manifest_mapping.contains_key(*asset_id))
                    .cloned()
                    .collect::<Vec<_>>();
                let unexpected_manifest_entries = manifest_mapping
                    .keys()
                    .filter(|asset_id| !expected_manifest.contains_key(*asset_id))
                    .cloned()
                    .collect::<Vec<_>>();
                let mismatched_manifest_paths = expected_manifest
                    .iter()
                    .filter_map(|(asset_id, expected_path)| {
                        manifest_mapping.get(asset_id).and_then(|actual_path| {
                            if actual_path == expected_path {
                                None
                            } else {
                                Some(json!({
                                    "asset_id": asset_id,
                                    "expected": expected_path,
                                    "actual": actual_path,
                                }))
                            }
                        })
                    })
                    .collect::<Vec<_>>();
                if !missing_manifest_entries.is_empty()
                    || !unexpected_manifest_entries.is_empty()
                    || !mismatched_manifest_paths.is_empty()
                {
                    diagnostics.push(hala_notebook_validation_report(
                        "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISMATCH",
                        "warning",
                        "archived notebook workspace asset manifest does not match the frozen foundation asset set",
                        &[
                            ("missing_asset_ids", json!(missing_manifest_entries)),
                            ("unexpected_asset_ids", json!(unexpected_manifest_entries)),
                            ("mismatched_paths", json!(mismatched_manifest_paths)),
                        ],
                    ));
                    valid = false;
                }
                manifest_mapping
            }
            _ => {
                diagnostics.push(hala_notebook_validation_report(
                    "HALA_NOTEBOOK_ARCHIVE_MANIFEST_LOAD_FAILED",
                    "warning",
                    "archived notebook workspace asset manifest could not be loaded as a formal asset",
                    &[
                        ("manifest_path", json!(manifest_path_string)),
                        ("error", json!("unable to load typed notebook asset manifest")),
                    ],
                ));
                valid = false;
                BTreeMap::new()
            }
        }
    };

    for (asset_id, relative_path) in &expected_manifest {
        let asset_path = root.join(relative_path);
        let asset_path_string = asset_path.display().to_string();
        if !asset_path.exists() {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_ARCHIVE_ASSET_MISSING",
                "warning",
                "archived notebook workspace is missing a frozen asset",
                &[
                    ("asset_id", json!(asset_id)),
                    ("expected_path", json!(asset_path_string)),
                ],
            ));
            valid = false;
            continue;
        }

        let loaded_asset = match hala_notebook_load_typed_formal_asset(&asset_path_string) {
            Some(asset) => asset,
            None => {
                diagnostics.push(hala_notebook_validation_report(
                    "HALA_NOTEBOOK_ARCHIVE_ASSET_LOAD_FAILED",
                    "warning",
                    "archived notebook workspace asset could not be loaded through the formal typed loader",
                    &[
                        ("asset_id", json!(asset_id)),
                        ("asset_path", json!(asset_path_string)),
                        ("error", json!("unable to load typed notebook asset")),
                    ],
                ));
                valid = false;
                continue;
            }
        };

        let expected_asset = match hala_notebook_load_typed_formal_asset(asset_id) {
            Some(asset) => asset,
            None => {
                diagnostics.push(hala_notebook_validation_report(
                    "HALA_NOTEBOOK_ARCHIVE_ASSET_EXPECTATION_MISSING",
                    "warning",
                    "embedded frozen notebook asset payload is unavailable for archive validation",
                    &[
                        ("asset_id", json!(asset_id)),
                        ("asset_path", json!(asset_path_string)),
                    ],
                ));
                valid = false;
                continue;
            }
        };

        if loaded_asset != expected_asset {
            diagnostics.push(hala_notebook_validation_report(
                "HALA_NOTEBOOK_ARCHIVE_ASSET_CONTENT_MISMATCH",
                "warning",
                "archived notebook workspace asset payload diverges from the frozen foundation contract",
                &[
                    ("asset_id", json!(asset_id)),
                    ("asset_path", json!(asset_path_string)),
                ],
            ));
            valid = false;
        }
    }

    if valid {
        diagnostics.push(hala_notebook_validation_report(
            "HALA_NOTEBOOK_ARCHIVE_VALIDATED",
            "info",
            "archived notebook workspace preserves the frozen asset manifest and typed asset payloads",
            &[
                ("asset_count", json!(expected_manifest.len())),
                ("root", json!(root.display().to_string())),
            ],
        ));
    }

    HalaNotebookValidationReport {
        validation_id: "archived_workspace.interactive_notebook_kernel".to_owned(),
        valid,
        diagnostics,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde::Serialize;
    use serde_json::Value;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn assert_serialized_matches_asset<T>(value: &T, asset_json: &str)
    where
        T: Serialize,
    {
        let actual = serde_json::to_value(value).unwrap();
        let expected: Value = serde_json::from_str(asset_json).unwrap();
        assert_eq!(actual, expected);
    }

    #[test]
    fn notebook_foundation_bundle_matches_frozen_asset() {
        assert_serialized_matches_asset(
            &hala_notebook_foundation_bundle(),
            HALA_NOTEBOOK_FOUNDATION_BUNDLE_JSON,
        );
    }

    #[test]
    fn notebook_foundation_manifest_summarizes_frozen_bundle_assets() {
        let manifest = hala_notebook_foundation_manifest();
        let foundation_bundle = hala_notebook_foundation_bundle();
        let workspace_bundle_names = hala_notebook_workspace_bundle_names();

        assert_eq!(
            manifest.get("packet"),
            Some(&json!(foundation_bundle.foundation_packet.packet.clone()))
        );
        assert_eq!(manifest.get("stage"), Some(&json!("foundation_frozen")));
        assert_eq!(
            manifest.get("version_semantics"),
            Some(&json!(HALA_NOTEBOOK_OBJECT_VERSION_TAG))
        );
        assert_eq!(
            manifest.get("workspace_entry_id"),
            Some(&json!(foundation_bundle.workspace_entry.entry_id.clone()))
        );
        assert_eq!(
            manifest.get("foundation_packet"),
            Some(&hala_notebook_json_value(
                &foundation_bundle.foundation_packet
            ))
        );
        assert_eq!(
            manifest.get("foundation_bundle"),
            Some(&hala_notebook_json_value(&foundation_bundle))
        );
        assert_eq!(
            manifest.get("workspace_entry"),
            Some(&hala_notebook_json_value(
                &foundation_bundle.workspace_entry
            ))
        );
        assert_eq!(
            manifest.get("workspace_bundle_names"),
            Some(&json!(workspace_bundle_names.clone()))
        );
        assert_eq!(
            manifest.get("asset_manifest"),
            Some(&hala_notebook_json_value(&foundation_bundle.asset_manifest))
        );
        assert_eq!(
            manifest.get("validation"),
            Some(&hala_notebook_json_value(&foundation_bundle.validation))
        );

        let asset_paths = manifest
            .get("asset_paths")
            .and_then(Value::as_array)
            .expect("foundation manifest should expose asset paths");
        assert_eq!(asset_paths.len(), foundation_bundle.asset_manifest.len());
        assert!(asset_paths.contains(&json!("rsrc/hala-notebook/foundation_packet.json")));
        assert!(asset_paths.contains(&json!(
            "rsrc/hala-notebook/workspace_bundles/notebook-kernel-teaching-sample.json"
        )));
        assert!(asset_paths.contains(&json!(
            "rsrc/hala-notebook/shell_workspace_bridges/interactive-usability-regression-pack.json"
        )));
    }

    #[test]
    fn notebook_workspace_bundle_assets_match_frozen_resources() {
        for sample_pack_id in hala_notebook_workspace_bundle_names() {
            let bundle = hala_notebook_workspace_bundle(&sample_pack_id).unwrap();
            let expected_json = hala_notebook_workspace_bundle_asset_json(&sample_pack_id).unwrap();
            assert_serialized_matches_asset(&bundle, expected_json);
        }
    }

    #[test]
    fn notebook_workspace_bundles_expose_frozen_route_catalog() {
        let expected_route_catalog = hala_notebook_workspace_route_catalog();
        for sample_pack_id in hala_notebook_workspace_bundle_names() {
            let bundle = hala_notebook_workspace_bundle(&sample_pack_id).unwrap();
            assert_eq!(bundle.workspace_route_catalog, expected_route_catalog);
            assert_eq!(
                bundle.workspace_route_catalog,
                bundle.workspace_entry.route_catalog
            );
        }
    }

    #[test]
    fn notebook_shell_workspace_bridges_are_exposed_from_workspace_bundles() {
        let foundation_bundle = hala_notebook_foundation_bundle();
        assert_eq!(
            foundation_bundle.packet,
            HALA_NOTEBOOK_FOUNDATION_BUNDLE_PACKET
        );
        assert_eq!(foundation_bundle.shell_workspace_bridges.len(), 3);

        for sample_pack_id in hala_notebook_workspace_bundle_names() {
            let bridge = hala_notebook_shell_workspace_bridge(&sample_pack_id).unwrap();
            assert_eq!(bridge.packet, HALA_NOTEBOOK_SHELL_BRIDGE_PACKET);
            assert_eq!(bridge.sample_pack_id, sample_pack_id);
            assert_eq!(bridge.schema_version, HALA_NOTEBOOK_OBJECT_SCHEMA_VERSION);
            assert_eq!(bridge.version_tag, HALA_NOTEBOOK_OBJECT_VERSION_TAG);
            assert_eq!(
                bridge.asset_path,
                format!("shell_workspace_bridges/{}", sample_pack_id)
            );
            assert!(!bridge.workspace_session_json.is_empty());
            assert!(!bridge.active_context_json.is_empty());
            assert!(!bridge.layout_state_json.is_empty());
            assert!(!bridge.result_dock_json.is_empty());
            assert!(!bridge.crash_recovery_snapshot_json.is_empty());
        }
    }

    #[test]
    fn notebook_shell_workspace_bridge_validation_passes_for_frozen_assets() {
        for sample_pack_id in hala_notebook_workspace_bundle_names() {
            let validation =
                hala_notebook_validate_shell_workspace_bridge(&sample_pack_id).unwrap();
            assert!(validation.valid);
            assert_eq!(
                validation.validation_id,
                format!("shell_workspace_bridge.{sample_pack_id}")
            );
            assert!(validation
                .diagnostics
                .iter()
                .any(|record| record.code == "HALA_NOTEBOOK_SHELL_BRIDGE_VALIDATED"));
        }
    }

    #[test]
    fn notebook_shell_workspace_bridge_validation_detects_contract_drift() {
        let sample_pack = hala_notebook_teaching_sample_pack();
        let mut bridge =
            hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample").unwrap();
        bridge.packet = "P1-NOTEBOOK-SHELL-BRIDGE-DRIFT".to_owned();
        bridge
            .result_dock_payload
            .insert("max_entries".to_owned(), json!(1));

        let validation =
            hala_notebook_validate_shell_workspace_bridge_for_sample(&sample_pack, Some(&bridge));

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SHELL_BRIDGE_PACKET_INVALID"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SHELL_BRIDGE_RESULT_CAPACITY_INVALID"));
    }

    #[test]
    fn notebook_workspace_entry_validation_passes_for_frozen_assets() {
        let validation = hala_notebook_validate_workspace_entry(&hala_notebook_workspace_entry());
        assert!(validation.valid);
        assert_eq!(
            validation.validation_id,
            "workspace_entry.interactive_notebook_kernel"
        );
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_WORKSPACE_ENTRY_VALIDATED"));
    }

    #[test]
    fn notebook_workspace_entry_validation_detects_scheduler_route_drift() {
        let mut workspace_entry = hala_notebook_workspace_entry();
        workspace_entry.scheduler_entry =
            "hala.scheduler.interactive_notebook_kernel.drift".to_owned();

        let validation = hala_notebook_validate_workspace_entry(&workspace_entry);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_WORKSPACE_SCHEDULER_INVALID"));
    }

    #[test]
    fn notebook_foundation_bundle_validation_passes_for_frozen_assets() {
        let validation =
            hala_notebook_validate_foundation_bundle(&hala_notebook_foundation_bundle());
        assert!(validation.valid);
        assert_eq!(
            validation.validation_id,
            "foundation_bundle.interactive_notebook_kernel"
        );
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_FOUNDATION_BUNDLE_VALIDATED"));
    }

    #[test]
    fn notebook_foundation_freeze_readiness_report_validation_passes_for_frozen_asset() {
        let validation = hala_notebook_validate_foundation_freeze_readiness_report(
            &hala_notebook_foundation_freeze_readiness_report(),
        );
        assert!(validation.valid);
        assert_eq!(
            validation.validation_id,
            "foundation_freeze_readiness_report.interactive_notebook_kernel"
        );
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_VALIDATED"
        }));
    }

    #[test]
    fn notebook_foundation_freeze_readiness_report_validation_detects_contract_and_state_drift() {
        let mut readiness = hala_notebook_foundation_freeze_readiness_report();
        readiness.report_id = "foundation_freeze_readiness_report.drift".to_owned();
        readiness.packet = "P1-NOTEBOOK-FOUNDATION-DRIFT".to_owned();
        readiness.asset_path = "foundation_freeze_readiness_report.drift".to_owned();
        readiness.foundation_ready = !readiness.foundation_ready;
        readiness.public_capabilities = vec!["formal_notebook_session_object".to_owned()];
        readiness.ipynb_import_export_bridge_exit_condition = "drifted_exit_condition".to_owned();
        readiness.reference_threshold_semantics = std::collections::BTreeMap::from([(
            "jupyterlab_workflow_reference".to_owned(),
            "drifted".to_owned(),
        )]);

        let validation = hala_notebook_validate_foundation_freeze_readiness_report(&readiness);

        assert!(!validation.valid);
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ID_INVALID"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PACKET_INVALID"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_ASSET_PATH_INVALID"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code
                == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_FOUNDATION_READY_MISMATCH"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code
                == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_PUBLIC_CAPABILITY_MISMATCH"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code
                == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_IPYNB_EXIT_CONDITION_MISMATCH"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code
                == "HALA_NOTEBOOK_FOUNDATION_FREEZE_READINESS_REPORT_REFERENCE_THRESHOLD_MISMATCH"
        }));
    }

    #[test]
    fn notebook_foundation_bundle_validation_detects_stage_deliverable_drift() {
        let mut foundation_bundle = hala_notebook_foundation_bundle();
        foundation_bundle
            .stage_deliverables
            .retain(|deliverable| deliverable.category != "template");
        if let Some(deliverable) = foundation_bundle
            .stage_deliverables
            .iter_mut()
            .find(|deliverable| deliverable.category == "integration")
        {
            deliverable.asset_path = "shell_workspace_bridges_missing".to_owned();
        }

        let validation = hala_notebook_validate_foundation_bundle(&foundation_bundle);

        assert!(!validation.valid);
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_CATEGORY_MISSING"
        }));
        assert!(validation.diagnostics.iter().any(|record| {
            record.code == "HALA_NOTEBOOK_FOUNDATION_BUNDLE_STAGE_DELIVERABLE_ASSET_UNRESOLVED"
        }));
    }

    #[test]
    fn notebook_sample_validation_detects_reference_profile_drift() {
        let mut sample_pack =
            crate::foundation::hala_notebook_interactive_usability_regression_pack();
        sample_pack.reference_profile = "vscode_notebook_reference_drift".to_owned();

        let validation = hala_notebook_validate_sample_pack_impl(&sample_pack);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_REFERENCE_PROFILE_INVALID"));
    }

    #[test]
    fn notebook_sample_validation_detects_frozen_object_contract_drift() {
        let mut sample_pack = crate::foundation::hala_notebook_teaching_sample_pack();
        sample_pack.workspace_result_pack.execution_traces[0].schema_version = 7;
        sample_pack.workspace_result_pack.variable_snapshots[0].diagnostic_tags = vec![
            "notebook.variable_snapshot".to_owned(),
            "notebook.private_cache".to_owned(),
        ];
        sample_pack
            .recovery_cache_pack
            .recovery_record
            .project_entry = "hala.project.interactive_notebook_kernel.drift".to_owned();
        sample_pack
            .workspace_result_pack
            .session_object
            .workspace_targets = vec!["desktop_shell.workspace".to_owned()];

        let validation = hala_notebook_validate_sample_pack_impl(&sample_pack);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_OBJECT_SCHEMA_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_OBJECT_DIAGNOSTIC_TAG_INVALID"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_OBJECT_ROUTE_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_SESSION_TARGET_MISMATCH"));
    }

    #[test]
    fn notebook_sample_validation_detects_runtime_and_pack_contract_drift() {
        let mut sample_pack = crate::foundation::hala_notebook_teaching_sample_pack();
        sample_pack.workspace_result_pack.schema_version = 7;
        sample_pack.recovery_cache_pack.version_tag = "hala.notebook.private_cache".to_owned();
        sample_pack.recovery_cache_pack.project_entry = "private_notebook_project".to_owned();
        sample_pack.workspace_result_pack.execution_traces[0].runtime_status =
            "NOTEBOOK_OK".to_owned();
        sample_pack.workspace_result_pack.execution_traces[0].error_domain =
            "NOTEBOOK_DOMAIN".to_owned();
        sample_pack.workspace_result_pack.variable_snapshots[0].runtime_status =
            "HALA_NOTEBOOK_READY".to_owned();
        sample_pack
            .recovery_cache_pack
            .recovery_record
            .runtime_status = "NOTEBOOK_RECOVERED".to_owned();
        sample_pack.recovery_cache_pack.recovery_record.error_domain =
            "HALA_DOMAIN_NOTEBOOK".to_owned();
        sample_pack
            .recovery_cache_pack
            .recovery_record
            .cache_asset_path = "private_notebook_cache".to_owned();

        let validation = hala_notebook_validate_sample_pack_impl(&sample_pack);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_PACK_SCHEMA_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_PACK_VERSION_TAG_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_PACK_ROUTE_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_RUNTIME_STATUS_INVALID"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_ERROR_DOMAIN_INVALID"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_SAMPLE_RECOVERY_CACHE_ASSET_MISMATCH"));
    }

    #[test]
    fn notebook_list_formal_assets_tracks_manifest_keys() {
        let manifest = hala_notebook_asset_manifest();
        let listed = hala_notebook_list_formal_assets();
        let expected = manifest.keys().cloned().collect::<Vec<_>>();
        assert_eq!(listed, expected);
        assert!(listed.contains(&"foundation_bundle".to_string()));
        assert!(listed.contains(&"workspace_bundle:notebook-kernel-teaching-sample".to_string()));
        assert!(
            listed.contains(&"shell_workspace_bridge:notebook-kernel-teaching-sample".to_string())
        );
    }

    #[test]
    fn notebook_load_formal_asset_supports_ids_and_relative_paths() {
        let manifest_by_id = hala_notebook_load_formal_asset("asset_manifest").unwrap();
        let manifest_by_path = hala_notebook_load_formal_asset("asset_manifest.json").unwrap();
        let manifest_by_dot_path =
            hala_notebook_load_formal_asset("./asset_manifest.json").unwrap();
        assert_eq!(manifest_by_id, manifest_by_path);
        assert_eq!(manifest_by_id, manifest_by_dot_path);

        let foundation_by_id = hala_notebook_load_formal_asset("foundation_bundle").unwrap();
        let foundation_by_path = hala_notebook_load_formal_asset("foundation_bundle.json").unwrap();
        let foundation_by_dot_path =
            hala_notebook_load_formal_asset("./foundation_bundle.json").unwrap();
        assert_eq!(foundation_by_id, foundation_by_path);
        assert_eq!(foundation_by_id, foundation_by_dot_path);

        let teaching_by_id =
            hala_notebook_load_formal_asset("workspace_bundle:notebook-kernel-teaching-sample")
                .unwrap();
        let teaching_by_path = hala_notebook_load_formal_asset(
            "workspace_bundles/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        let teaching_by_windows_path = hala_notebook_load_formal_asset(
            ".\\workspace_bundles\\notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(teaching_by_id, teaching_by_path);
        assert_eq!(teaching_by_id, teaching_by_windows_path);

        let shell_bridge_by_id = hala_notebook_load_formal_asset(
            "shell_workspace_bridge:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let shell_bridge_by_path = hala_notebook_load_formal_asset(
            "shell_workspace_bridges/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        let shell_bridge_by_windows_path = hala_notebook_load_formal_asset(
            ".\\shell_workspace_bridges\\notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(shell_bridge_by_id, shell_bridge_by_path);
        assert_eq!(shell_bridge_by_id, shell_bridge_by_windows_path);
    }

    #[test]
    fn notebook_formal_asset_from_value_infers_asset_types_without_hints() {
        let asset_manifest = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("asset_manifest").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            asset_manifest,
            HalaNotebookFormalAsset::AssetManifest(hala_notebook_asset_manifest())
        );

        let foundation_bundle = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("foundation_bundle").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            foundation_bundle,
            HalaNotebookFormalAsset::FoundationBundle(hala_notebook_foundation_bundle())
        );

        let readiness_report = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("foundation_freeze_readiness_report").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            readiness_report,
            HalaNotebookFormalAsset::FoundationFreezeReadinessReport(
                hala_notebook_foundation_freeze_readiness_report()
            )
        );

        let workspace_entry = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("workspace_entry").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            workspace_entry,
            HalaNotebookFormalAsset::WorkspaceEntry(hala_notebook_workspace_entry())
        );

        let workspace_route_catalog = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("workspace_route_catalog").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            workspace_route_catalog,
            HalaNotebookFormalAsset::WorkspaceRouteCatalog(hala_notebook_workspace_route_catalog())
        );

        let foundation_packet = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("foundation_packet").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            foundation_packet,
            HalaNotebookFormalAsset::FoundationPacket(hala_notebook_foundation_packet())
        );

        let hardware_evaluation = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("hardware_promotion_evaluation").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            hardware_evaluation,
            HalaNotebookFormalAsset::HardwarePromotionEvaluation(
                hala_notebook_hardware_promotion_evaluation()
            )
        );

        let workspace_result_pack = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset(
                "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
            )
            .unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            workspace_result_pack,
            HalaNotebookFormalAsset::WorkspaceSessionResultObjectPack(
                hala_notebook_workspace_session_result_object_pack(
                    "notebook-kernel-teaching-sample"
                )
                .unwrap()
            )
        );

        let recovery_cache_pack = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset(
                "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
            )
            .unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            recovery_cache_pack,
            HalaNotebookFormalAsset::ExecutionRecoveryCachePack(
                hala_notebook_execution_recovery_cache_pack("notebook-kernel-teaching-sample")
                    .unwrap()
            )
        );

        let sample_pack = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("notebook_kernel_teaching_sample").unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            sample_pack,
            HalaNotebookFormalAsset::SamplePack(hala_notebook_teaching_sample_pack())
        );

        let workspace_bundle = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset("workspace_bundle:notebook-kernel-teaching-sample")
                .unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            workspace_bundle,
            HalaNotebookFormalAsset::WorkspaceBundle(
                hala_notebook_workspace_bundle("notebook-kernel-teaching-sample").unwrap()
            )
        );

        let shell_bridge = hala_notebook_formal_asset_from_value(
            hala_notebook_load_formal_asset(
                "shell_workspace_bridge:notebook-kernel-teaching-sample",
            )
            .unwrap(),
            None,
        )
        .unwrap();
        assert_eq!(
            shell_bridge,
            HalaNotebookFormalAsset::ShellWorkspaceBridge(
                hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample").unwrap()
            )
        );
    }

    #[test]
    fn notebook_load_typed_formal_asset_supports_ids_relative_paths_and_absolute_paths() {
        let manifest_by_id = hala_notebook_load_typed_formal_asset("asset_manifest").unwrap();
        let manifest_by_path =
            hala_notebook_load_typed_formal_asset("asset_manifest.json").unwrap();
        assert_eq!(manifest_by_id, manifest_by_path);
        assert_eq!(
            manifest_by_id,
            HalaNotebookFormalAsset::AssetManifest(hala_notebook_asset_manifest())
        );

        let foundation_by_id = hala_notebook_load_typed_formal_asset("foundation_bundle").unwrap();
        let foundation_by_path =
            hala_notebook_load_typed_formal_asset("foundation_bundle.json").unwrap();
        assert_eq!(foundation_by_id, foundation_by_path);
        assert_eq!(
            foundation_by_id,
            HalaNotebookFormalAsset::FoundationBundle(hala_notebook_foundation_bundle())
        );

        let readiness_by_id =
            hala_notebook_load_typed_formal_asset("foundation_freeze_readiness_report").unwrap();
        let readiness_by_path =
            hala_notebook_load_typed_formal_asset("foundation_freeze_readiness_report.json")
                .unwrap();
        assert_eq!(readiness_by_id, readiness_by_path);

        let route_catalog_by_id =
            hala_notebook_load_typed_formal_asset("workspace_route_catalog").unwrap();
        let route_catalog_by_path =
            hala_notebook_load_typed_formal_asset("workspace_entry/notebook_workspace_routes.json")
                .unwrap();
        assert_eq!(route_catalog_by_id, route_catalog_by_path);

        let result_pack_by_id = hala_notebook_load_typed_formal_asset(
            "workspace_session_result_object_pack:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let result_pack_by_path = hala_notebook_load_typed_formal_asset(
            "workspace_session_result_packs/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(result_pack_by_id, result_pack_by_path);

        let recovery_pack_by_id = hala_notebook_load_typed_formal_asset(
            "execution_recovery_cache_pack:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let recovery_pack_by_path = hala_notebook_load_typed_formal_asset(
            "execution_recovery_cache_packs/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(recovery_pack_by_id, recovery_pack_by_path);

        let workspace_bundle_by_id = hala_notebook_load_typed_formal_asset(
            "workspace_bundle:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let workspace_bundle_by_path = hala_notebook_load_typed_formal_asset(
            "workspace_bundles/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(workspace_bundle_by_id, workspace_bundle_by_path);

        let shell_bridge_by_id = hala_notebook_load_typed_formal_asset(
            "shell_workspace_bridge:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let shell_bridge_by_path = hala_notebook_load_typed_formal_asset(
            "shell_workspace_bridges/notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        let shell_bridge_by_windows_path = hala_notebook_load_typed_formal_asset(
            ".\\shell_workspace_bridges\\notebook-kernel-teaching-sample.json",
        )
        .unwrap();
        assert_eq!(shell_bridge_by_id, shell_bridge_by_path);
        assert_eq!(shell_bridge_by_id, shell_bridge_by_windows_path);

        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala-notebook-typed-load-{unique}"));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }
        let written = hala_notebook_archive_workspace(&root).unwrap();

        let absolute_path = written
            .get("shell_workspace_bridge:notebook-kernel-teaching-sample")
            .unwrap();
        let shell_bridge_by_absolute_path =
            hala_notebook_load_typed_formal_asset(absolute_path.as_str()).unwrap();
        assert_eq!(shell_bridge_by_id, shell_bridge_by_absolute_path);

        let reference_ipynb_by_id = hala_notebook_load_typed_formal_asset(
            "reference_ipynb:notebook-kernel-teaching-sample",
        )
        .unwrap();
        let reference_ipynb_by_path = hala_notebook_load_typed_formal_asset(
            "reference_ipynb/notebook_kernel_teaching_sample.ipynb",
        )
        .unwrap();
        assert_eq!(reference_ipynb_by_id, reference_ipynb_by_path);
        match reference_ipynb_by_id {
            HalaNotebookFormalAsset::ReferenceNotebook(value) => {
                assert_eq!(
                    value["metadata"]["hala"]["sample_pack_id"],
                    json!("notebook-kernel-teaching-sample")
                );
            }
            other => panic!("unexpected asset type: {other:?}"),
        }

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn notebook_load_typed_formal_asset_supports_direct_frozen_object_ids() {
        let session = hala_notebook_load_typed_formal_asset(
            "notebook_session_object:notebook-kernel-teaching-sample",
        )
        .unwrap();
        assert_eq!(
            session,
            HalaNotebookFormalAsset::NotebookSessionObject(
                hala_notebook_workspace_session_result_object_pack(
                    "notebook-kernel-teaching-sample"
                )
                .unwrap()
                .session_object
            )
        );

        let trace = hala_notebook_load_typed_formal_asset(
            "cell_execution_trace:notebook-kernel-teaching-sample:cell-001#1",
        )
        .unwrap();
        assert_eq!(
            trace,
            HalaNotebookFormalAsset::CellExecutionTrace(
                hala_notebook_execution_recovery_cache_pack("notebook-kernel-teaching-sample")
                    .unwrap()
                    .execution_traces
                    .into_iter()
                    .find(|item| item.cell_id == "cell-001" && item.execution_index == 1)
                    .unwrap()
            )
        );

        let snapshot = hala_notebook_load_typed_formal_asset(
            "variable_snapshot:notebook-kernel-teaching-sample:snap-teaching-grid",
        )
        .unwrap();
        assert_eq!(
            snapshot,
            HalaNotebookFormalAsset::VariableSnapshot(
                hala_notebook_execution_recovery_cache_pack("notebook-kernel-teaching-sample")
                    .unwrap()
                    .variable_snapshots
                    .into_iter()
                    .find(|item| item.snapshot_id == "snap-teaching-grid")
                    .unwrap()
            )
        );

        let recovery = hala_notebook_load_typed_formal_asset(
            "recovery_record:notebook-kernel-teaching-sample",
        )
        .unwrap();
        assert_eq!(
            recovery,
            HalaNotebookFormalAsset::RecoveryRecord(
                hala_notebook_execution_recovery_cache_pack("notebook-kernel-teaching-sample")
                    .unwrap()
                    .recovery_record
            )
        );
    }

    #[test]
    fn notebook_archive_workspace_writes_expected_assets() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala-notebook-archive-{unique}"));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }

        let written = hala_notebook_archive_workspace(&root).unwrap();
        assert_eq!(written.len(), HALA_NOTEBOOK_RESOURCE_ASSETS.len());
        assert!(written.contains_key("asset_manifest"));
        assert!(written.contains_key("foundation_bundle"));
        assert!(written.contains_key("workspace_bundle:interactive-usability-regression-pack"));
        assert!(
            written.contains_key("shell_workspace_bridge:interactive-usability-regression-pack")
        );
        assert!(written.contains_key("reference_ipynb:notebook-kernel-teaching-sample"));
        assert_eq!(
            fs::read_to_string(root.join("asset_manifest.json")).unwrap(),
            hala_notebook_asset_manifest_json(),
        );
        assert_eq!(
            fs::read_to_string(root.join("foundation_bundle.json")).unwrap(),
            HALA_NOTEBOOK_FOUNDATION_BUNDLE_JSON,
        );

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn notebook_write_workspace_entry_assets_emits_frozen_workspace_assets() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!(
            "hala-notebook-write-workspace-entry-assets-{unique}"
        ));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }

        let (workspace_entry_path, workspace_route_catalog_path) =
            hala_notebook_write_workspace_entry_assets(&root).unwrap();
        assert_eq!(
            workspace_entry_path,
            root.join("workspace_entry/notebook_workspace_entry.json")
        );
        assert_eq!(
            workspace_route_catalog_path,
            root.join("workspace_entry/notebook_workspace_routes.json")
        );
        assert_eq!(
            fs::read_to_string(root.join("workspace_entry/notebook_workspace_entry.json")).unwrap(),
            HALA_NOTEBOOK_WORKSPACE_ENTRY_JSON,
        );
        assert_eq!(
            fs::read_to_string(root.join("workspace_entry/notebook_workspace_routes.json"))
                .unwrap(),
            HALA_NOTEBOOK_WORKSPACE_ROUTE_CATALOG_JSON,
        );

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn notebook_write_helpers_emit_expected_bundle_assets() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala-notebook-write-helpers-{unique}"));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }

        let workspace_paths = hala_notebook_write_workspace_bundles(&root).unwrap();
        assert_eq!(workspace_paths.len(), 3);
        assert_eq!(
            fs::read_to_string(root.join("workspace_bundles/notebook-kernel-teaching-sample.json"))
                .unwrap(),
            HALA_NOTEBOOK_TEACHING_WORKSPACE_BUNDLE_JSON,
        );

        let result_pack_paths =
            hala_notebook_write_workspace_session_result_object_packs(&root).unwrap();
        assert_eq!(result_pack_paths.len(), 3);
        assert_eq!(
            fs::read_to_string(
                root.join("workspace_session_result_packs/notebook-kernel-teaching-sample.json")
            )
            .unwrap(),
            HALA_NOTEBOOK_TEACHING_WORKSPACE_RESULT_PACK_JSON,
        );

        let recovery_paths = hala_notebook_write_execution_recovery_cache_packs(&root).unwrap();
        assert_eq!(recovery_paths.len(), 3);
        assert_eq!(
            fs::read_to_string(
                root.join("execution_recovery_cache_packs/notebook-kernel-teaching-sample.json")
            )
            .unwrap(),
            HALA_NOTEBOOK_TEACHING_RECOVERY_CACHE_PACK_JSON,
        );

        let shell_paths = hala_notebook_write_shell_workspace_bridges(&root).unwrap();
        assert_eq!(shell_paths.len(), 3);
        assert_eq!(
            fs::read_to_string(
                root.join("shell_workspace_bridges/notebook-kernel-teaching-sample.json")
            )
            .unwrap(),
            HALA_NOTEBOOK_TEACHING_SHELL_BRIDGE_JSON,
        );

        let foundation_paths = hala_notebook_write_foundation_assets(&root).unwrap();
        assert_eq!(foundation_paths.len(), HALA_NOTEBOOK_RESOURCE_ASSETS.len());
        assert_eq!(
            fs::read_to_string(root.join("asset_manifest.json")).unwrap(),
            hala_notebook_asset_manifest_json(),
        );

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn notebook_validate_archived_workspace_passes_for_frozen_archive() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala-notebook-archive-validate-{unique}"));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }

        hala_notebook_archive_workspace(&root).unwrap();
        let validation = hala_notebook_validate_archived_workspace(&root);

        assert!(validation.valid);
        assert_eq!(
            validation.validation_id,
            "archived_workspace.interactive_notebook_kernel"
        );
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_ARCHIVE_VALIDATED"));

        let _ = fs::remove_dir_all(root);
    }

    #[test]
    fn notebook_validate_archived_workspace_detects_manifest_and_asset_drift() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala-notebook-archive-drift-{unique}"));
        if root.exists() {
            let _ = fs::remove_dir_all(&root);
        }

        hala_notebook_archive_workspace(&root).unwrap();

        let manifest_path = root.join("asset_manifest.json");
        let mut manifest: Value =
            serde_json::from_str(&fs::read_to_string(&manifest_path).unwrap()).unwrap();
        manifest.as_object_mut().unwrap().insert(
            "foundation_bundle".to_owned(),
            json!("foundation_bundle.drift.json"),
        );
        fs::write(
            &manifest_path,
            serde_json::to_string_pretty(&manifest).unwrap(),
        )
        .unwrap();

        let bundle_path = root.join("foundation_bundle.json");
        let mut bundle: Value =
            serde_json::from_str(&fs::read_to_string(&bundle_path).unwrap()).unwrap();
        bundle
            .as_object_mut()
            .unwrap()
            .insert("packet".to_owned(), json!("P1-NOTEBOOK-BUNDLE-DRIFT"));
        fs::write(&bundle_path, serde_json::to_string_pretty(&bundle).unwrap()).unwrap();

        let validation = hala_notebook_validate_archived_workspace(&root);

        assert!(!validation.valid);
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_ARCHIVE_MANIFEST_MISMATCH"));
        assert!(validation
            .diagnostics
            .iter()
            .any(|record| record.code == "HALA_NOTEBOOK_ARCHIVE_ASSET_CONTENT_MISMATCH"));

        let _ = fs::remove_dir_all(root);
    }
}
