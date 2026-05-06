use std::collections::{BTreeMap, BTreeSet};
use std::f64::consts::PI;
use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

use crate::ffi::{
    HALA_ERR_ALLOC, HALA_ERR_CONVERGENCE, HALA_ERR_DTYPE, HALA_ERR_INDEX, HALA_ERR_INVALID_ARG,
    HALA_ERR_NOT_IMPLEMENTED, HALA_ERR_NULL_PTR, HALA_ERR_SHAPE, HALA_ERR_SINGULAR, HALA_OK,
};
use crate::visualization::{
    visualization_2d_acceptance_report as typed_visualization_2d_acceptance_report,
    visualization_2d_acceptance_sample as typed_visualization_2d_acceptance_sample,
    visualization_2d_acceptance_sample_package as typed_visualization_2d_acceptance_sample_package,
    visualization_2d_first_usable_readiness_report as typed_visualization_2d_first_usable_readiness_report,
    visualization_2d_foundation_packet,
    visualization_2d_foundation_readiness as typed_visualization_2d_foundation_readiness,
    visualization_2d_phase_progression as typed_visualization_2d_phase_progression,
    visualization_2d_preview_surface_contract as typed_visualization_2d_preview_surface_contract,
    visualization_2d_scene_cache_package as typed_visualization_2d_scene_cache_package,
    visualization_2d_teaching_sample_package as typed_visualization_2d_teaching_sample_package,
    visualization_2d_whole_machine_commitment as typed_visualization_2d_whole_machine_commitment,
    visualization_2d_whole_machine_routes as typed_visualization_2d_whole_machine_routes,
    visualization_2d_workspace_entry as typed_visualization_2d_workspace_entry,
    Visualization2DAcceptanceGate, Visualization2DAcceptanceReport,
    Visualization2DAcceptanceSample, Visualization2DAxisConfigTable, Visualization2DAxisScale,
    Visualization2DChartObject, Visualization2DCommitmentLevel, Visualization2DDiagnosticRecord,
    Visualization2DExternalBridge, Visualization2DExternalBridgePlan,
    Visualization2DFormalAssetPack, Visualization2DFormalObject, Visualization2DGateDimension,
    Visualization2DLineStyle, Visualization2DPlotKind, Visualization2DResultDescriptionCard,
    Visualization2DResultObjectPackage, Visualization2DSceneCachePackage,
    Visualization2DSeriesBinding, Visualization2DSeriesStyleArchive,
    Visualization2DSeriesStyleEntry, Visualization2DStage, Visualization2DStageDeliverable,
    Visualization2DTemplateAsset, Visualization2DWholeMachineCommitment,
    Visualization2DWorkflowContract, Visualization2DWorkspaceEntry,
    HALA_VISUALIZATION_2D_FOUNDATION_BACKFLOW_TARGETS, HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
    HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
    HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS, HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA,
    HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID,
};

pub const VISUALIZATION_2D_ACCEPTANCE_GATES_JSON: &str =
    include_str!("../../../src/hala/visualization/assets/visualization_2d_acceptance_gates.json");
pub const VISUALIZATION_2D_ACCEPTANCE_SAMPLES_JSON: &str =
    include_str!("../../../src/hala/visualization/assets/visualization_2d_acceptance_samples.json");
pub const VISUALIZATION_2D_CAPABILITY_COMMITMENTS_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_capability_commitments.json"
);
pub const VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON: &str =
    include_str!("../../../src/hala/visualization/assets/visualization_2d_backflow_contract.json");
pub const VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_relationship_contracts.json"
);
pub const VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_diagnostic_contracts.json"
);
pub const VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_external_bridge_plan.json"
);
pub const VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_performance_baseline.json"
);
pub const VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json"
);
pub const VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON: &str = include_str!(
    "../../../src/hala/visualization/assets/visualization_2d_workspace_templates.json"
);

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationAssetManifestEntry {
    pub asset_name: &'static str,
    pub version: &'static str,
    pub asset_path: String,
    pub digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFormalObjectAsset {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: String,
    pub commitment: String,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
    pub version: &'static str,
    pub digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<VisualizationAssetDiffEntry>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFrozenAssetDriftEntry {
    pub asset_name: String,
    pub expected_digest: String,
    pub actual_digest: String,
    pub missing_top_level_fields: Vec<String>,
    pub unexpected_top_level_fields: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFrozenAssetAlignmentReport {
    pub version_tag: String,
    pub checked_assets: Vec<String>,
    pub aligned_assets: Vec<String>,
    pub missing_assets: Vec<String>,
    pub unexpected_assets: Vec<String>,
    pub drifted_assets: Vec<VisualizationFrozenAssetDriftEntry>,
    pub passed: bool,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct VisualizationFoundationAssetValidationMissingAssets {
    pub manifest_assets: Vec<String>,
    pub governance_assets: Vec<String>,
    pub supporting_assets: Vec<String>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct VisualizationFoundationAssetValidationChecks {
    pub manifest_assets_registered: bool,
    pub governance_assets_registered: bool,
    pub supporting_assets_registered: bool,
    pub public_capabilities_frozen: bool,
    pub internal_validation_capabilities_frozen: bool,
    pub acceptance_dimensions_frozen: bool,
    pub public_samples_frozen: bool,
    pub deliverable_categories_complete: bool,
    pub bridge_governance_frozen: bool,
    pub formal_objects_frozen: bool,
    pub whole_machine_routes_frozen: bool,
    pub preview_surface_routed: bool,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct VisualizationFoundationAssetValidationSummary {
    pub version_tag: String,
    pub stage: String,
    pub asset_count: usize,
    pub manifest_asset_count: usize,
    pub public_capability_ids: Vec<String>,
    pub internal_validation_capability_ids: Vec<String>,
    pub public_sample_ids: Vec<String>,
    pub internal_validation_sample_ids: Vec<String>,
    pub formal_object_ids: Vec<String>,
    pub whole_machine_route_ids: Vec<String>,
    pub acceptance_gate_dimensions: Vec<String>,
    pub deliverable_categories: Vec<String>,
    pub preview_surface_id: String,
    pub preview_surface_asset: String,
    pub missing_assets: VisualizationFoundationAssetValidationMissingAssets,
    pub checks: VisualizationFoundationAssetValidationChecks,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct VisualizationFoundationReadiness {
    pub packet: &'static str,
    pub current_stage: &'static str,
    pub promotion_target: &'static str,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub formal_object_count: usize,
    pub workflow_count: usize,
    pub stage_deliverable_count: usize,
    pub acceptance_sample_count: usize,
    pub public_sample_count: usize,
    pub whole_machine_route_count: usize,
    pub foundation_backflow_target_count: usize,
    pub shared_reuse_point_count: usize,
    pub public_capability_coverage_ratio: f64,
    pub internal_validation_coverage_ratio: f64,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub stage_deliverable_coverage_ratio: f64,
    pub acceptance_sample_coverage_ratio: f64,
    pub public_sample_coverage_ratio: f64,
    pub whole_machine_route_coverage_ratio: f64,
    pub foundation_backflow_target_coverage_ratio: f64,
    pub shared_reuse_point_coverage_ratio: f64,
    pub bridge_exit_coverage_ratio: f64,
    pub shared_foundation_alignment_ratio: f64,
    pub reference_profile_coverage_ratio: f64,
    pub public_acceptance_pass_ratio: f64,
    pub acceptance_pass_ratio: f64,
    pub gate_statuses: BTreeMap<String, bool>,
    pub blocking_items: Vec<String>,
    pub promotion_ready: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationPhaseProgressionStep {
    pub stage: String,
    pub focus: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFirstUsableReadinessReport {
    pub packet: String,
    pub current_stage: String,
    pub target_stage: String,
    pub target_stage_focus: String,
    pub status: String,
    pub foundation_ready: bool,
    pub acceptance_all_passed: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub external_bridge_count: usize,
    pub whole_machine_route_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_evaluation_lane_count: usize,
    pub pending_promotion_capability_ids: Vec<String>,
    pub blocking_bridge_ids: Vec<String>,
    pub missing_delivery_categories: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationTemplateValidationReport {
    pub package_id: String,
    pub template_asset: String,
    pub validated_template_ids: Vec<String>,
    pub missing_fields: BTreeMap<String, Vec<String>>,
    pub contract_mismatches: BTreeMap<String, Vec<String>>,
    pub passed: bool,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub version_tag: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationCapabilityCommitment {
    pub capability_id: String,
    pub current_commitment: String,
    pub delivery_stage: String,
    pub promotion_stage: Option<String>,
    pub workflow_scope: Vec<String>,
    pub evidence_assets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationBackflowReusePoint {
    pub reuse_id: String,
    pub foundation_owner: String,
    pub foundation_asset: String,
    pub reuse_kind: String,
    pub purpose: String,
    pub required_objects: Vec<String>,
    pub workflow_lanes: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub writeback_target: String,
    pub commitment: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationBackflowWorkflowRelationship {
    pub workflow_id: String,
    pub required_objects: Vec<String>,
    pub outputs: Vec<String>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct VisualizationExternalBridgePolicy {
    pub temporary_bridge_scope: String,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationBackflowContract {
    pub packet: String,
    pub topic: String,
    pub workflow_stage: String,
    pub version_tag: String,
    pub asset_path: String,
    pub foundation_freeze_ready: bool,
    pub writeback_rule: String,
    pub foundation_backflow_targets: Vec<String>,
    pub shared_reuse_points: Vec<VisualizationBackflowReusePoint>,
    pub required_reuse_kinds: Vec<String>,
    pub workflow_relationships: Vec<VisualizationBackflowWorkflowRelationship>,
    pub integration_targets: Vec<String>,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub external_bridge_policy: VisualizationExternalBridgePolicy,
    pub supporting_assets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationRelationshipWorkflow {
    pub workflow_id: String,
    pub relationship_type: String,
    pub frozen_objects: Vec<String>,
    pub outputs: Vec<String>,
    pub reference_profile: String,
    pub integration_targets: Vec<String>,
    pub notes: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationReferenceRelationship {
    pub reference_profile: String,
    pub relationship_type: String,
    pub allowed_scope: Vec<String>,
    pub prohibited_scope: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationSharedFoundationRelationship {
    pub foundation_id: String,
    pub reused_contracts: Vec<String>,
    pub prohibited_forks: Vec<String>,
    pub rationale: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationRelationshipContracts {
    pub object_type: String,
    pub version_tag: String,
    pub stage: String,
    pub workflow_relationships: Vec<VisualizationRelationshipWorkflow>,
    pub reference_relationships: Vec<VisualizationReferenceRelationship>,
    pub shared_foundation_relationships: Vec<VisualizationSharedFoundationRelationship>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationDiagnosticTagRequirement {
    pub tag_id: String,
    pub source: String,
    pub applies_to: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationDiagnosticCode {
    pub code: String,
    pub severity: String,
    pub trigger: String,
    pub formal_response: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationDiagnosticContracts {
    pub object_type: String,
    pub version_tag: String,
    pub stage: String,
    pub required_diagnostic_tags: Vec<VisualizationDiagnosticTagRequirement>,
    pub diagnostic_codes: Vec<VisualizationDiagnosticCode>,
    pub error_model_rules: Vec<String>,
    pub acceptance_sample_required_tags: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct VisualizationPerformanceBaselineProfile {
    pub profile_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub render_strategy_id: String,
    pub peak_render_time_ms: f64,
    pub regression_pass_rate: f64,
    pub performance_gate: String,
    pub evidence_assets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationHardwareEvaluationLane {
    pub lane_id: String,
    pub current_commitment: String,
    pub promotion_stage: String,
    pub benchmark_focus: String,
    pub promotion_rule: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct VisualizationPerformanceBaseline {
    pub object_type: String,
    pub version_tag: String,
    pub stage: String,
    pub baseline_profiles: Vec<VisualizationPerformanceBaselineProfile>,
    pub hardware_evaluation_lanes: Vec<VisualizationHardwareEvaluationLane>,
    pub mainline_promotion_policy: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFreezeManifestFormalObject {
    pub object_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub commitment: String,
    pub required_by_workflows: Vec<String>,
    pub integration_targets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFreezeManifestFormalAssetPack {
    pub pack_id: String,
    pub asset_path: String,
    pub contained_assets: Vec<String>,
    pub reuse_workflows: Vec<String>,
    pub commitment: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFreezeManifestWorkflow {
    pub workflow_id: String,
    pub display_name: String,
    pub required_objects: Vec<String>,
    pub outputs: Vec<String>,
    pub commitment: String,
    pub reference_profile: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFreezeManifestTemplateAsset {
    pub template_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub asset_path: String,
    pub commitment: String,
    pub reference_profile: String,
    pub public_example: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFreezeManifestStageDeliverable {
    pub deliverable_id: String,
    pub category: String,
    pub asset_path: String,
    pub stage: String,
    pub commitment: String,
    pub audience: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationFoundationFreezeManifest {
    pub object_type: String,
    pub packet: String,
    pub stage: String,
    pub version_tag: String,
    pub asset_files: Vec<String>,
    pub formal_governance_assets: BTreeMap<String, String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_only_capabilities: Vec<String>,
    pub formal_objects: Vec<VisualizationFreezeManifestFormalObject>,
    pub formal_asset_packs: Vec<VisualizationFreezeManifestFormalAssetPack>,
    pub workflows_served: Vec<VisualizationFreezeManifestWorkflow>,
    pub template_assets: Vec<VisualizationFreezeManifestTemplateAsset>,
    pub stage_deliverables: Vec<VisualizationFreezeManifestStageDeliverable>,
    pub asset_paths: Vec<String>,
    pub integration_targets: Vec<String>,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub reference_profiles: Vec<String>,
    pub workspace_entry_id: String,
    pub backflow_contract_asset: String,
    pub foundation_backflow_targets: Vec<String>,
    pub public_sample_ids: Vec<String>,
    pub stage_exit_criteria: Vec<String>,
    pub hardware_evaluation_lanes: Vec<String>,
    pub external_bridge_count: usize,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspaceFormalObjectTemplate {
    pub template_id: String,
    pub object_id: String,
    pub asset_kind: String,
    pub schema_version: u32,
    pub required_fields: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub integration_targets: Vec<String>,
    pub runtime_alignment: Vec<String>,
    pub entry_fields: Vec<String>,
    pub explanation_reference_profiles: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspacePackageTemplate {
    pub template_id: String,
    pub asset_kind: String,
    pub required_objects: Vec<String>,
    pub required_fields: Vec<String>,
    pub workspace_record_kind: Option<String>,
    pub runtime_alignment: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspaceWholeMachineEntry {
    pub entry_id: String,
    pub accepted_record_kinds: Vec<String>,
    pub default_preview_asset: Option<String>,
    pub required_assets: Vec<String>,
    pub required_contract_assets: Vec<String>,
    pub required_diagnostic_tags: Vec<String>,
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct VisualizationWorkspacePreviewSurface {
    pub surface_id: String,
    pub asset_path: String,
    pub bridge_exit_conditions: Vec<String>,
    pub required_contract_assets: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspaceTemplates {
    pub object_type: String,
    pub version_tag: String,
    pub workspace_entry_id: String,
    pub foundation_assets: BTreeMap<String, String>,
    pub formal_object_templates: Vec<VisualizationWorkspaceFormalObjectTemplate>,
    pub package_templates: Vec<VisualizationWorkspacePackageTemplate>,
    pub whole_machine_entries: Vec<VisualizationWorkspaceWholeMachineEntry>,
    pub preview_surface: VisualizationWorkspacePreviewSurface,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspaceSurfaceRecord {
    pub kind: String,
    pub sample_id: String,
    pub asset: String,
    pub surface_id: Option<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct VisualizationWorkspaceArchiveManifest {
    pub object_type: String,
    pub packet: String,
    pub stage: Visualization2DStage,
    pub schema_version: u32,
    pub version_tag: String,
    pub archive_manifest_asset: String,
    pub public_only: bool,
    pub workspace_surface_sample_id: Option<String>,
    pub archived_sample_ids: Vec<String>,
    pub workspace_assets: BTreeMap<String, String>,
    pub workflow_bundle_assets: BTreeMap<String, String>,
    pub sample_pack_assets: BTreeMap<String, String>,
    pub sample_archive_roots: BTreeMap<String, String>,
    pub workspace_surface_assets: BTreeMap<String, String>,
    pub metadata_assets: BTreeMap<String, String>,
    pub governance_assets: BTreeMap<String, String>,
    pub archive_entry_count: usize,
}

#[derive(Clone, Debug)]
struct VisualizationSeriesArchiveEntry {
    series_id: &'static str,
    label: &'static str,
    color_hex: &'static str,
    line_style: &'static str,
    marker: &'static str,
    line_width: f64,
    marker_size: f64,
    alpha: f64,
    z_index: i32,
    x_values: Vec<f64>,
    y_values: Vec<f64>,
}

#[derive(Clone, Debug)]
struct VisualizationSamplePackage {
    sample_id: &'static str,
    package_id: &'static str,
    result_id: &'static str,
    chart_id: &'static str,
    display_name: &'static str,
    chart_kind: &'static str,
    x_axis_id: &'static str,
    y_axis_id: &'static str,
    axis_table_id: &'static str,
    x_label: &'static str,
    y_label: &'static str,
    x_scale: &'static str,
    y_scale: &'static str,
    x_limits: Option<(f64, f64)>,
    y_limits: Option<(f64, f64)>,
    grid_enabled: bool,
    legend_enabled: bool,
    tick_count: usize,
    aspect_mode: &'static str,
    style_archive_id: &'static str,
    palette_id: &'static str,
    title: &'static str,
    summary: &'static str,
    interpretation: &'static str,
    scenario: &'static str,
    evidence_assets: &'static [&'static str],
    render_strategy_id: &'static str,
    peak_render_time_ms: f64,
    regression_pass_rate: f64,
    workflow_id: &'static str,
    reference_profile: &'static str,
    public_example: bool,
    series: Vec<VisualizationSeriesArchiveEntry>,
}

fn hala_visualization_2d_asset_file(name: &str) -> Option<&'static str> {
    match name {
        "visualization_2d_acceptance_gates" => Some("visualization_2d_acceptance_gates.json"),
        "visualization_2d_acceptance_samples" => Some("visualization_2d_acceptance_samples.json"),
        "visualization_2d_capability_commitments" => {
            Some("visualization_2d_capability_commitments.json")
        }
        "visualization_2d_backflow_contract" => Some("visualization_2d_backflow_contract.json"),
        "visualization_2d_relationship_contracts" => {
            Some("visualization_2d_relationship_contracts.json")
        }
        "visualization_2d_diagnostic_contracts" => {
            Some("visualization_2d_diagnostic_contracts.json")
        }
        "visualization_2d_external_bridge_plan" => {
            Some("visualization_2d_external_bridge_plan.json")
        }
        "visualization_2d_performance_baseline" => {
            Some("visualization_2d_performance_baseline.json")
        }
        "visualization_2d_foundation_freeze_manifest" => {
            Some("visualization_2d_foundation_freeze_manifest.json")
        }
        "visualization_2d_workspace_templates" => Some("visualization_2d_workspace_templates.json"),
        _ => None,
    }
}

fn hala_visualization_2d_asset_root() -> io::Result<PathBuf> {
    let root =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../src/hala/visualization/assets");
    match root.canonicalize() {
        Ok(path) => Ok(path),
        Err(_) => Ok(root),
    }
}

fn hala_visualization_2d_asset_path_internal(name: &str) -> io::Result<Option<PathBuf>> {
    let Some(file_name) = hala_visualization_2d_asset_file(name) else {
        return Ok(None);
    };
    let path = hala_visualization_2d_asset_root()?.join(file_name);
    let resolved = path.canonicalize().unwrap_or(path);
    Ok(Some(resolved))
}

fn hala_visualization_2d_json_string_field(
    text: &'static str,
    field: &str,
) -> Option<&'static str> {
    let needle = format!("\"{}\":", field);
    let start = text.find(&needle)?;
    let rest = &text[start + needle.len()..];
    let first_quote = rest.find('"')?;
    let after_quote = &rest[first_quote + 1..];
    let end_quote = after_quote.find('"')?;
    Some(&after_quote[..end_quote])
}

fn hala_visualization_2d_skip_ws(bytes: &[u8], mut index: usize) -> usize {
    while index < bytes.len() && bytes[index].is_ascii_whitespace() {
        index += 1;
    }
    index
}

fn hala_visualization_2d_extract_balanced_range(
    text: &str,
    start: usize,
    open: u8,
    close: u8,
) -> Option<(usize, usize)> {
    let bytes = text.as_bytes();
    let mut index = start;
    let mut depth = 0usize;
    let mut in_string = false;
    let mut escaped = false;

    if start >= bytes.len() || bytes[start] != open {
        return None;
    }

    while index < bytes.len() {
        let byte = bytes[index];
        if in_string {
            if escaped {
                escaped = false;
            } else if byte == b'\\' {
                escaped = true;
            } else if byte == b'"' {
                in_string = false;
            }
            index += 1;
            continue;
        }

        if byte == b'"' {
            in_string = true;
        } else if byte == open {
            depth += 1;
        } else if byte == close {
            depth -= 1;
            if depth == 0 {
                return Some((start, index + 1));
            }
        }
        index += 1;
    }

    None
}

fn hala_visualization_2d_parse_json_string(
    bytes: &[u8],
    mut index: usize,
) -> Option<(String, usize)> {
    let mut value = String::new();
    let mut escaped = false;

    if index >= bytes.len() || bytes[index] != b'"' {
        return None;
    }
    index += 1;

    while index < bytes.len() {
        let byte = bytes[index];
        if escaped {
            match byte {
                b'"' => value.push('"'),
                b'\\' => value.push('\\'),
                b'/' => value.push('/'),
                b'b' => value.push('\u{0008}'),
                b'f' => value.push('\u{000c}'),
                b'n' => value.push('\n'),
                b'r' => value.push('\r'),
                b't' => value.push('\t'),
                b'u' => {
                    if index + 4 >= bytes.len() {
                        return None;
                    }
                    let hex = std::str::from_utf8(&bytes[index + 1..index + 5]).ok()?;
                    let codepoint = u16::from_str_radix(hex, 16).ok()?;
                    value.push(char::from_u32(u32::from(codepoint))?);
                    index += 4;
                }
                _ => return None,
            }
            escaped = false;
            index += 1;
            continue;
        }

        if byte == b'\\' {
            escaped = true;
            index += 1;
            continue;
        }
        if byte == b'"' {
            return Some((value, index + 1));
        }

        value.push(byte as char);
        index += 1;
    }

    None
}

fn hala_visualization_2d_extract_named_value<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let bytes = text.as_bytes();
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let mut index = hala_visualization_2d_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_visualization_2d_skip_ws(bytes, index + 1);
        if index >= bytes.len() {
            return None;
        }

        return match bytes[index] {
            b'{' => hala_visualization_2d_extract_balanced_range(text, index, b'{', b'}')
                .map(|(start, end)| &text[start..end]),
            b'[' => hala_visualization_2d_extract_balanced_range(text, index, b'[', b']')
                .map(|(start, end)| &text[start..end]),
            b'"' => hala_visualization_2d_parse_json_string(bytes, index)
                .map(|(_, end)| &text[index..end]),
            _ => {
                let mut end = index;
                while end < bytes.len()
                    && bytes[end] != b','
                    && bytes[end] != b'}'
                    && bytes[end] != b']'
                {
                    end += 1;
                }
                Some(text[index..end].trim())
            }
        };
    }

    None
}

fn hala_visualization_2d_extract_named_array<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let value = hala_visualization_2d_extract_named_value(text, field)?;
    if value.as_bytes().first().copied() == Some(b'[') {
        Some(value)
    } else {
        None
    }
}

fn hala_visualization_2d_extract_named_object<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let value = hala_visualization_2d_extract_named_value(text, field)?;
    if value.as_bytes().first().copied() == Some(b'{') {
        Some(value)
    } else {
        None
    }
}

fn hala_visualization_2d_json_string_field_owned(text: &str, field: &str) -> Option<String> {
    let value = hala_visualization_2d_extract_named_value(text, field)?;
    let bytes = value.as_bytes();
    let (parsed, _) = hala_visualization_2d_parse_json_string(bytes, 0)?;
    Some(parsed)
}

fn hala_visualization_2d_json_bool_field(text: &str, field: &str) -> Option<bool> {
    match hala_visualization_2d_extract_named_value(text, field)?.trim() {
        "true" => Some(true),
        "false" => Some(false),
        _ => None,
    }
}

fn hala_visualization_2d_json_number_field(text: &str, field: &str) -> Option<f64> {
    hala_visualization_2d_extract_named_value(text, field)?
        .trim()
        .parse::<f64>()
        .ok()
}

fn hala_visualization_2d_json_u32_field(text: &str, field: &str) -> Option<u32> {
    hala_visualization_2d_extract_named_value(text, field)?
        .trim()
        .parse::<u32>()
        .ok()
}

fn hala_visualization_2d_json_array_strings(text: &str) -> Option<Vec<String>> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_visualization_2d_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }
        let (value, next_index) = hala_visualization_2d_parse_json_string(bytes, index)?;
        values.push(value);
        index = next_index;
    }

    Some(values)
}

fn hala_visualization_2d_json_string_array_field_owned(
    text: &str,
    field: &str,
) -> Option<Vec<String>> {
    let array = hala_visualization_2d_extract_named_array(text, field)?;
    hala_visualization_2d_json_array_strings(array)
}

fn hala_visualization_2d_json_array_objects<'a>(text: &'a str) -> Vec<&'a str> {
    let bytes = text.as_bytes();
    let mut objects = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_visualization_2d_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'{' {
            break;
        }
        if let Some((start, end)) =
            hala_visualization_2d_extract_balanced_range(text, index, b'{', b'}')
        {
            objects.push(&text[start..end]);
            index = end;
            continue;
        }
        break;
    }

    objects
}

fn hala_visualization_2d_object_array<'a>(text: &'a str, field: &str) -> Vec<&'a str> {
    match hala_visualization_2d_extract_named_array(text, field) {
        Some(array_text) => hala_visualization_2d_json_array_objects(array_text),
        None => Vec::new(),
    }
}

fn hala_visualization_2d_json_string_map(text: &str) -> Option<BTreeMap<String, String>> {
    let bytes = text.as_bytes();
    let mut values = BTreeMap::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_visualization_2d_skip_ws(bytes, index);
        if index + 1 >= bytes.len() {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }

        let (key, next_index) = hala_visualization_2d_parse_json_string(bytes, index)?;
        index = hala_visualization_2d_skip_ws(bytes, next_index);
        if index >= bytes.len() || bytes[index] != b':' {
            return None;
        }
        index = hala_visualization_2d_skip_ws(bytes, index + 1);
        let (value, next_index) = hala_visualization_2d_parse_json_string(bytes, index)?;
        values.insert(key, value);
        index = next_index;
    }

    Some(values)
}

fn hala_visualization_2d_json_map_field(text: &str, field: &str) -> BTreeMap<String, String> {
    match hala_visualization_2d_extract_named_object(text, field) {
        Some(object_text) => hala_visualization_2d_json_string_map(object_text).unwrap_or_default(),
        None => BTreeMap::new(),
    }
}

fn hala_visualization_2d_skip_json_value(text: &str, index: usize) -> Option<usize> {
    let bytes = text.as_bytes();
    let index = hala_visualization_2d_skip_ws(bytes, index);
    if index >= bytes.len() {
        return None;
    }
    match bytes[index] {
        b'{' => hala_visualization_2d_extract_balanced_range(text, index, b'{', b'}')
            .map(|(_, end)| end),
        b'[' => hala_visualization_2d_extract_balanced_range(text, index, b'[', b']')
            .map(|(_, end)| end),
        b'"' => hala_visualization_2d_parse_json_string(bytes, index).map(|(_, end)| end),
        _ => {
            let mut end = index;
            while end < bytes.len() && bytes[end] != b',' && bytes[end] != b'}' {
                end += 1;
            }
            Some(end)
        }
    }
}

fn hala_visualization_2d_top_level_json_fields(text: &str) -> Vec<String> {
    let bytes = text.as_bytes();
    let mut fields = BTreeSet::new();
    let mut index = hala_visualization_2d_skip_ws(bytes, 0);

    if index >= bytes.len() || bytes[index] != b'{' {
        return Vec::new();
    }
    index += 1;

    while index < bytes.len() {
        index = hala_visualization_2d_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b'}' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        if bytes[index] != b'"' {
            break;
        }
        let Some((field, next_index)) = hala_visualization_2d_parse_json_string(bytes, index)
        else {
            break;
        };
        index = hala_visualization_2d_skip_ws(bytes, next_index);
        if index >= bytes.len() || bytes[index] != b':' {
            break;
        }
        fields.insert(field);
        match hala_visualization_2d_skip_json_value(text, index + 1) {
            Some(next_index) => index = next_index,
            None => break,
        }
    }

    fields.into_iter().collect()
}

fn hala_visualization_2d_json_escape(text: &str) -> String {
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

fn hala_visualization_2d_json_string_array<T: AsRef<str>>(items: &[T]) -> String {
    let mut json = String::from("[");
    for (index, item) in items.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\"",
            hala_visualization_2d_json_escape(item.as_ref())
        );
    }
    json.push(']');
    json
}

fn hala_visualization_2d_json_number(value: f64) -> String {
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

fn hala_visualization_2d_json_number_array(values: &[f64]) -> String {
    let mut json = String::from("[");
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        json.push_str(&hala_visualization_2d_json_number(*value));
    }
    json.push(']');
    json
}

fn hala_visualization_2d_json_optional_limits(limits: Option<(f64, f64)>) -> String {
    match limits {
        Some((lower, upper)) => {
            format!(
                "[{}, {}]",
                hala_visualization_2d_json_number(lower),
                hala_visualization_2d_json_number(upper)
            )
        }
        None => "null".to_string(),
    }
}

fn hala_visualization_2d_svg_escape(text: &str) -> String {
    let mut escaped = String::with_capacity(text.len());
    for ch in text.chars() {
        match ch {
            '&' => escaped.push_str("&amp;"),
            '<' => escaped.push_str("&lt;"),
            '>' => escaped.push_str("&gt;"),
            '"' => escaped.push_str("&quot;"),
            '\'' => escaped.push_str("&#39;"),
            _ => escaped.push(ch),
        }
    }
    escaped
}

fn hala_visualization_2d_sha256_hex(text: &str) -> String {
    const INITIAL: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
        0x5be0cd19,
    ];
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2,
    ];

    fn rotr(value: u32, bits: u32) -> u32 {
        (value >> bits) | (value << (32 - bits))
    }

    let mut state = INITIAL;
    let mut data = text.as_bytes().to_vec();
    let bit_len = (data.len() as u64) * 8;

    data.push(0x80);
    while (data.len() % 64) != 56 {
        data.push(0);
    }
    data.extend_from_slice(&bit_len.to_be_bytes());

    for chunk in data.chunks_exact(64) {
        let mut schedule = [0u32; 64];
        let mut index = 0usize;

        while index < 16 {
            let base = index * 4;
            schedule[index] = u32::from_be_bytes([
                chunk[base],
                chunk[base + 1],
                chunk[base + 2],
                chunk[base + 3],
            ]);
            index += 1;
        }

        while index < 64 {
            let s0 = rotr(schedule[index - 15], 7)
                ^ rotr(schedule[index - 15], 18)
                ^ (schedule[index - 15] >> 3);
            let s1 = rotr(schedule[index - 2], 17)
                ^ rotr(schedule[index - 2], 19)
                ^ (schedule[index - 2] >> 10);
            schedule[index] = schedule[index - 16]
                .wrapping_add(s0)
                .wrapping_add(schedule[index - 7])
                .wrapping_add(s1);
            index += 1;
        }

        let mut a = state[0];
        let mut b = state[1];
        let mut c = state[2];
        let mut d = state[3];
        let mut e = state[4];
        let mut f = state[5];
        let mut g = state[6];
        let mut h = state[7];

        index = 0;
        while index < 64 {
            let sum1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            let choose = (e & f) ^ ((!e) & g);
            let temp1 = h
                .wrapping_add(sum1)
                .wrapping_add(choose)
                .wrapping_add(K[index])
                .wrapping_add(schedule[index]);
            let sum0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            let majority = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = sum0.wrapping_add(majority);

            h = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
            index += 1;
        }

        state[0] = state[0].wrapping_add(a);
        state[1] = state[1].wrapping_add(b);
        state[2] = state[2].wrapping_add(c);
        state[3] = state[3].wrapping_add(d);
        state[4] = state[4].wrapping_add(e);
        state[5] = state[5].wrapping_add(f);
        state[6] = state[6].wrapping_add(g);
        state[7] = state[7].wrapping_add(h);
    }

    let mut digest = String::with_capacity(64);
    for word in state {
        let _ = write!(&mut digest, "{word:08x}");
    }
    digest
}

fn hala_visualization_2d_commitment_name(level: Visualization2DCommitmentLevel) -> &'static str {
    match level {
        Visualization2DCommitmentLevel::PublicMainline => "public_mainline",
        Visualization2DCommitmentLevel::InternalValidation => "internal_validation",
    }
}

fn hala_visualization_2d_stage_name(stage: Visualization2DStage) -> &'static str {
    match stage {
        Visualization2DStage::FoundationFrozen => "foundation_frozen",
        Visualization2DStage::FirstUsableCapability => "first_usable_capability",
        Visualization2DStage::CrossModuleCoordination => "cross_module_coordination",
        Visualization2DStage::PerformanceClosure => "performance_closure",
    }
}

fn hala_visualization_2d_gate_dimension_name(
    dimension: Visualization2DGateDimension,
) -> &'static str {
    match dimension {
        Visualization2DGateDimension::FunctionalCompleteness => "functional_completeness",
        Visualization2DGateDimension::NumericalStability => "numerical_stability",
        Visualization2DGateDimension::PerformanceCeiling => "performance_ceiling",
    }
}

fn hala_visualization_2d_plot_kind_name(kind: Visualization2DPlotKind) -> &'static str {
    match kind {
        Visualization2DPlotKind::Line => "line",
        Visualization2DPlotKind::Scatter => "scatter",
        Visualization2DPlotKind::Bar => "bar",
        Visualization2DPlotKind::Histogram => "histogram",
        Visualization2DPlotKind::Contour => "contour",
        Visualization2DPlotKind::Heatmap => "heatmap",
    }
}

fn hala_visualization_2d_axis_scale_name(scale: Visualization2DAxisScale) -> &'static str {
    match scale {
        Visualization2DAxisScale::Linear => "linear",
        Visualization2DAxisScale::Log10 => "log10",
        Visualization2DAxisScale::SymLog => "symlog",
        Visualization2DAxisScale::Category => "category",
    }
}

fn hala_visualization_2d_line_style_name(style: Visualization2DLineStyle) -> &'static str {
    match style {
        Visualization2DLineStyle::Solid => "solid",
        Visualization2DLineStyle::Dash => "dash",
        Visualization2DLineStyle::Dot => "dot",
        Visualization2DLineStyle::DashDot => "dash_dot",
        Visualization2DLineStyle::Stem => "stem",
    }
}

fn hala_visualization_2d_status_name(status: i32) -> &'static str {
    match status {
        HALA_OK => "HALA_OK",
        HALA_ERR_NULL_PTR => "HALA_ERR_NULL_PTR",
        HALA_ERR_ALLOC => "HALA_ERR_ALLOC",
        HALA_ERR_SHAPE => "HALA_ERR_SHAPE",
        HALA_ERR_DTYPE => "HALA_ERR_DTYPE",
        HALA_ERR_INDEX => "HALA_ERR_INDEX",
        HALA_ERR_SINGULAR => "HALA_ERR_SINGULAR",
        HALA_ERR_CONVERGENCE => "HALA_ERR_CONVERGENCE",
        HALA_ERR_INVALID_ARG => "HALA_ERR_INVALID_ARG",
        HALA_ERR_NOT_IMPLEMENTED => "HALA_ERR_NOT_IMPLEMENTED",
        _ => "HALA_ERR_UNKNOWN",
    }
}

fn hala_visualization_2d_bool_name(value: bool) -> &'static str {
    if value {
        "true"
    } else {
        "false"
    }
}

fn hala_visualization_2d_coverage_ratio(covered: usize, expected: usize) -> f64 {
    if expected == 0 {
        1.0
    } else {
        covered as f64 / expected as f64
    }
}

fn hala_visualization_2d_json_bool_map(map: &BTreeMap<String, bool>) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in map.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_visualization_2d_json_escape(key),
            hala_visualization_2d_bool_name(*value),
        );
    }
    json.push('}');
    json
}

fn hala_visualization_2d_json_string_map_owned(values: &BTreeMap<String, String>) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": \"{}\"",
            hala_visualization_2d_json_escape(key),
            hala_visualization_2d_json_escape(value),
        );
    }
    json.push('}');
    json
}

fn hala_visualization_2d_json_string_array_map_owned(
    values: &BTreeMap<String, Vec<String>>,
) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": {}",
            hala_visualization_2d_json_escape(key),
            hala_visualization_2d_json_string_array(value),
        );
    }
    json.push('}');
    json
}

fn hala_visualization_2d_diagnostic_json(diagnostic: &Visualization2DDiagnosticRecord) -> String {
    format!(
        concat!(
            "{{",
            "\"code\": \"{}\", ",
            "\"severity\": \"{}\", ",
            "\"message\": \"{}\", ",
            "\"context\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(&diagnostic.code),
        hala_visualization_2d_json_escape(&diagnostic.severity),
        hala_visualization_2d_json_escape(&diagnostic.message),
        hala_visualization_2d_json_string_map_owned(&diagnostic.context),
    )
}

fn hala_visualization_2d_diagnostics_json(
    diagnostics: &[Visualization2DDiagnosticRecord],
) -> String {
    format!(
        "[{}]",
        diagnostics
            .iter()
            .map(hala_visualization_2d_diagnostic_json)
            .collect::<Vec<_>>()
            .join(", ")
    )
}

fn hala_visualization_2d_find_sample(
    name: &str,
) -> Option<&'static Visualization2DAcceptanceSample> {
    visualization_2d_foundation_packet()
        .acceptance_samples
        .iter()
        .find(|sample| sample.sample_id == name)
}

fn hala_visualization_2d_find_workflow(
    workflow_id: &str,
) -> Option<&'static Visualization2DWorkflowContract> {
    visualization_2d_foundation_packet()
        .workflows
        .iter()
        .find(|workflow| workflow.workflow_id == workflow_id)
}

fn hala_visualization_2d_formal_object_digest(object: &Visualization2DFormalObject) -> String {
    let payload = format!(
        "{}|{}|{}|{}|{}|{}",
        object.object_id,
        object.display_name,
        object.asset_path,
        hala_visualization_2d_commitment_name(object.commitment),
        object.required_by_workflows.join("|"),
        object.integration_targets.join("|"),
    );
    hala_visualization_2d_sha256_hex(&payload)
}

fn hala_visualization_2d_formal_asset_packs_json(
    packs: &[Visualization2DFormalAssetPack],
) -> String {
    let mut json = String::from("[");
    for (index, pack) in packs.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            concat!(
                "\n  {{",
                "\"pack_id\": \"{}\", ",
                "\"asset_path\": \"{}\", ",
                "\"contained_assets\": {}, ",
                "\"reuse_workflows\": {}, ",
                "\"commitment\": \"{}\"",
                "}}"
            ),
            hala_visualization_2d_json_escape(pack.pack_id),
            hala_visualization_2d_json_escape(pack.asset_path),
            hala_visualization_2d_json_string_array(pack.contained_assets),
            hala_visualization_2d_json_string_array(pack.reuse_workflows),
            hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(
                pack.commitment
            )),
        );
    }
    if !packs.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_workflow_contract_json(
    contract: &Visualization2DWorkflowContract,
) -> String {
    format!(
        concat!(
            "{{",
            "\"workflow_id\": \"{}\", ",
            "\"display_name\": \"{}\", ",
            "\"required_objects\": {}, ",
            "\"outputs\": {}, ",
            "\"commitment\": \"{}\", ",
            "\"reference_profile\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(contract.workflow_id),
        hala_visualization_2d_json_escape(contract.display_name),
        hala_visualization_2d_json_string_array(contract.required_objects),
        hala_visualization_2d_json_string_array(contract.outputs),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(
            contract.commitment
        )),
        hala_visualization_2d_json_escape(contract.reference_profile),
    )
}

fn hala_visualization_2d_workflow_contracts_json(
    contracts: &[Visualization2DWorkflowContract],
) -> String {
    let mut json = String::from("[");
    for (index, contract) in contracts.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "\n  {}",
            hala_visualization_2d_workflow_contract_json(contract)
        );
    }
    if !contracts.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_acceptance_sample_json(
    sample: &Visualization2DAcceptanceSample,
) -> String {
    format!(
        concat!(
            "{{",
            "\"sample_id\": \"{}\", ",
            "\"stage\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"workflow_id\": \"{}\", ",
            "\"sample_builder_id\": \"{}\", ",
            "\"asset_path\": \"{}\", ",
            "\"render_strategy_id\": \"{}\", ",
            "\"peak_render_time_ms\": {}, ",
            "\"regression_pass_rate\": {}, ",
            "\"expected_diagnostic_tags\": {}, ",
            "\"commitment\": \"{}\", ",
            "\"public_example\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(sample.sample_id),
        hala_visualization_2d_json_escape(hala_visualization_2d_stage_name(sample.stage)),
        hala_visualization_2d_json_escape(sample.scenario),
        hala_visualization_2d_json_escape(sample.workflow_id),
        hala_visualization_2d_json_escape(sample.sample_builder_id),
        hala_visualization_2d_json_escape(sample.asset_path),
        hala_visualization_2d_json_escape(sample.render_strategy_id),
        sample.peak_render_time_ms,
        sample.regression_pass_rate,
        hala_visualization_2d_json_string_array(sample.expected_diagnostic_tags),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(sample.commitment)),
        hala_visualization_2d_bool_name(sample.public_example),
    )
}

fn hala_visualization_2d_template_asset_json(asset: &Visualization2DTemplateAsset) -> String {
    format!(
        concat!(
            "{{",
            "\"template_id\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"workflow_id\": \"{}\", ",
            "\"asset_path\": \"{}\", ",
            "\"commitment\": \"{}\", ",
            "\"reference_profile\": \"{}\", ",
            "\"public_example\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(asset.template_id),
        hala_visualization_2d_json_escape(asset.scenario),
        hala_visualization_2d_json_escape(asset.workflow_id),
        hala_visualization_2d_json_escape(asset.asset_path),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(asset.commitment)),
        hala_visualization_2d_json_escape(asset.reference_profile),
        hala_visualization_2d_bool_name(asset.public_example),
    )
}

fn hala_visualization_2d_template_assets_json(assets: &[Visualization2DTemplateAsset]) -> String {
    let mut json = String::from("[");
    for (index, asset) in assets.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "\n  {}",
            hala_visualization_2d_template_asset_json(asset)
        );
    }
    if !assets.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_stage_deliverable_json(
    deliverable: &Visualization2DStageDeliverable,
) -> String {
    format!(
        concat!(
            "{{",
            "\"deliverable_id\": \"{}\", ",
            "\"category\": \"{}\", ",
            "\"asset_path\": \"{}\", ",
            "\"stage\": \"{}\", ",
            "\"commitment\": \"{}\", ",
            "\"audience\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(deliverable.deliverable_id),
        hala_visualization_2d_json_escape(deliverable.category),
        hala_visualization_2d_json_escape(deliverable.asset_path),
        hala_visualization_2d_json_escape(hala_visualization_2d_stage_name(deliverable.stage)),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(
            deliverable.commitment
        )),
        hala_visualization_2d_json_string_array(deliverable.audience),
    )
}

fn hala_visualization_2d_stage_deliverables_json(
    deliverables: &[Visualization2DStageDeliverable],
) -> String {
    let mut json = String::from("[");
    for (index, deliverable) in deliverables.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "\n  {}",
            hala_visualization_2d_stage_deliverable_json(deliverable)
        );
    }
    if !deliverables.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_external_bridge_json(bridge: &Visualization2DExternalBridge) -> String {
    format!(
        concat!(
            "{{",
            "\"bridge_id\": \"{}\", ",
            "\"upstream\": \"{}\", ",
            "\"scope\": \"{}\", ",
            "\"commitment\": \"{}\", ",
            "\"replacement_plan\": \"{}\", ",
            "\"exit_condition\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(bridge.bridge_id),
        hala_visualization_2d_json_escape(bridge.upstream),
        hala_visualization_2d_json_escape(bridge.scope),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(bridge.commitment)),
        hala_visualization_2d_json_escape(bridge.replacement_plan),
        hala_visualization_2d_json_escape(bridge.exit_condition),
    )
}

fn hala_visualization_2d_external_bridges_json(
    bridges: &[Visualization2DExternalBridge],
) -> String {
    let mut json = String::from("[");
    for (index, bridge) in bridges.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "\n  {}",
            hala_visualization_2d_external_bridge_json(bridge)
        );
    }
    if !bridges.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_bridge_plan_json(plan: &Visualization2DExternalBridgePlan) -> String {
    format!(
        concat!(
            "{{",
            "\"bridge_id\": \"{}\", ",
            "\"active_bridge\": \"{}\", ",
            "\"scope\": {}, ",
            "\"replacement_stage\": \"{}\", ",
            "\"exit_conditions\": {}, ",
            "\"commitment\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(plan.bridge_id),
        hala_visualization_2d_json_escape(plan.active_bridge),
        hala_visualization_2d_json_string_array(plan.scope),
        hala_visualization_2d_json_escape(hala_visualization_2d_stage_name(plan.replacement_stage)),
        hala_visualization_2d_json_string_array(plan.exit_conditions),
        hala_visualization_2d_json_escape(hala_visualization_2d_commitment_name(plan.commitment)),
    )
}

fn hala_visualization_2d_shared_foundation_alignment_json(
    entries: &[(&'static str, &'static str)],
) -> String {
    let mut json = String::from("{");
    for (index, (key, value)) in entries.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(
            &mut json,
            "\"{}\": \"{}\"",
            hala_visualization_2d_json_escape(key),
            hala_visualization_2d_json_escape(value),
        );
    }
    json.push('}');
    json
}

fn hala_visualization_2d_asset_manifest_json() -> String {
    let manifest = hala_visualization_2d_asset_manifest();
    let mut json = String::from("[");
    for (index, entry) in manifest.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            concat!(
                "\n  {{",
                "\"asset_name\": \"{}\", ",
                "\"version\": \"{}\", ",
                "\"asset_path\": \"{}\", ",
                "\"digest\": \"{}\"",
                "}}"
            ),
            hala_visualization_2d_json_escape(entry.asset_name),
            hala_visualization_2d_json_escape(entry.version),
            hala_visualization_2d_json_escape(&entry.asset_path),
            hala_visualization_2d_json_escape(&entry.digest),
        );
    }
    if !manifest.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_formal_objects_json(objects: &[VisualizationFormalObjectAsset]) -> String {
    let mut json = String::from("[");
    for (index, object) in objects.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            concat!(
                "\n  {{",
                "\"object_id\": \"{}\", ",
                "\"display_name\": \"{}\", ",
                "\"asset_path\": \"{}\", ",
                "\"commitment\": \"{}\", ",
                "\"required_by_workflows\": {}, ",
                "\"integration_targets\": {}, ",
                "\"version\": \"{}\", ",
                "\"digest\": \"{}\"",
                "}}"
            ),
            hala_visualization_2d_json_escape(object.object_id),
            hala_visualization_2d_json_escape(object.display_name),
            hala_visualization_2d_json_escape(&object.asset_path),
            hala_visualization_2d_json_escape(&object.commitment),
            hala_visualization_2d_json_string_array(&object.required_by_workflows),
            hala_visualization_2d_json_string_array(&object.integration_targets),
            hala_visualization_2d_json_escape(object.version),
            hala_visualization_2d_json_escape(&object.digest),
        );
    }
    if !objects.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_linear_space(start: f64, end: f64, count: usize) -> Vec<f64> {
    if count <= 1 {
        return vec![start];
    }
    let step = (end - start) / (count.saturating_sub(1) as f64);
    (0..count)
        .map(|index| start + (step * index as f64))
        .collect()
}

fn hala_visualization_2d_sample_package(
    sample: &'static Visualization2DAcceptanceSample,
    workflow: &'static Visualization2DWorkflowContract,
) -> io::Result<VisualizationSamplePackage> {
    let package = match sample.sample_builder_id {
        "teaching_sample" => {
            let x_values = hala_visualization_2d_linear_space(0.0, 2.0 * PI, 33);
            let sin_values = x_values.iter().map(|value| value.sin()).collect::<Vec<_>>();
            let cos_values = x_values.iter().map(|value| value.cos()).collect::<Vec<_>>();
            VisualizationSamplePackage {
                sample_id: sample.sample_id,
                package_id: "vis2d_teaching_package",
                result_id: "vis2d_teaching_card",
                chart_id: "vis2d_teaching_chart",
                display_name: "Teaching Example Chart",
                chart_kind: "line",
                x_axis_id: "x_axis",
                y_axis_id: "y_axis",
                axis_table_id: "vis2d_teaching_axis",
                x_label: "Angle (rad)",
                y_label: "Amplitude",
                x_scale: "linear",
                y_scale: "linear",
                x_limits: Some((0.0, 2.0 * PI)),
                y_limits: Some((-1.1, 1.1)),
                grid_enabled: true,
                legend_enabled: true,
                tick_count: 6,
                aspect_mode: "auto",
                style_archive_id: "vis2d_teaching_styles",
                palette_id: "hala.scientific.2d.default",
                title: "2D Scientific Plot Teaching Example",
                summary: "A formal teaching sample showing two analytical sequences with shared axis governance.",
                interpretation: "The result package demonstrates that chart, axis, style and explanation objects can move together as a formal asset.",
                scenario: sample.scenario,
                evidence_assets: &["visual_regression_gallery/vis2d_teaching_sample"],
                render_strategy_id: sample.render_strategy_id,
                peak_render_time_ms: sample.peak_render_time_ms,
                regression_pass_rate: sample.regression_pass_rate,
                workflow_id: sample.workflow_id,
                reference_profile: workflow.reference_profile,
                public_example: sample.public_example,
                series: vec![
                    VisualizationSeriesArchiveEntry {
                        series_id: "sin_wave",
                        label: "sin(x)",
                        color_hex: "#004E89",
                        line_style: "solid",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values: x_values.clone(),
                        y_values: sin_values,
                    },
                    VisualizationSeriesArchiveEntry {
                        series_id: "cos_wave",
                        label: "cos(x)",
                        color_hex: "#FF6B35",
                        line_style: "solid",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values,
                        y_values: cos_values,
                    },
                ],
            }
        }
        "reproduction_sample" => {
            let steps = (0..12).map(|value| value as f64).collect::<Vec<_>>();
            let error_norm = steps
                .iter()
                .map(|value| (-0.45 * value).exp())
                .collect::<Vec<_>>();
            let slice_energy = steps
                .iter()
                .map(|value| 1.0 - (-0.30 * value).exp())
                .collect::<Vec<_>>();
            VisualizationSamplePackage {
                sample_id: sample.sample_id,
                package_id: "vis3d_reproduction_package",
                result_id: "vis3d_reproduction_card",
                chart_id: "vis3d_reproduction_chart",
                display_name: "3D Reproduction Slice Report",
                chart_kind: "line",
                x_axis_id: "iteration_axis",
                y_axis_id: "slice_metric_axis",
                axis_table_id: "vis3d_reproduction_axis",
                x_label: "Iteration",
                y_label: "Slice Metric",
                x_scale: "linear",
                y_scale: "linear",
                x_limits: Some((0.0, 11.0)),
                y_limits: Some((0.0, 1.05)),
                grid_enabled: true,
                legend_enabled: true,
                tick_count: 6,
                aspect_mode: "auto",
                style_archive_id: "vis3d_reproduction_styles",
                palette_id: "hala.scientific.2d.default",
                title: "3D Visualization Reproduction Slice Report",
                summary: "A formal 2D slice report used inside a 3D visualization reproduction workflow.",
                interpretation: "The package proves that 2D scientific plotting can act as an official explanation surface for 3D experiment slices without leaving the formal object path.",
                scenario: sample.scenario,
                evidence_assets: &["visual_regression_gallery/vis3d_reproduction_slice_report"],
                render_strategy_id: sample.render_strategy_id,
                peak_render_time_ms: sample.peak_render_time_ms,
                regression_pass_rate: sample.regression_pass_rate,
                workflow_id: sample.workflow_id,
                reference_profile: workflow.reference_profile,
                public_example: sample.public_example,
                series: vec![
                    VisualizationSeriesArchiveEntry {
                        series_id: "slice_error_norm",
                        label: "slice error norm",
                        color_hex: "#2A9D8F",
                        line_style: "solid",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values: steps.clone(),
                        y_values: error_norm,
                    },
                    VisualizationSeriesArchiveEntry {
                        series_id: "slice_energy_capture",
                        label: "slice energy capture",
                        color_hex: "#6C757D",
                        line_style: "dash",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values: steps,
                        y_values: slice_energy,
                    },
                ],
            }
        }
        "regression_gallery" => {
            let x_values = hala_visualization_2d_linear_space(-3.0, 3.0, 49);
            let profile = x_values
                .iter()
                .map(|value| (-(value * value)).exp() * (3.0 * value).sin())
                .collect::<Vec<_>>();
            let envelope = x_values
                .iter()
                .map(|value| (-(value * value)).exp())
                .collect::<Vec<_>>();
            VisualizationSamplePackage {
                sample_id: sample.sample_id,
                package_id: "vis2d_regression_gallery_package",
                result_id: "vis2d_regression_gallery_card",
                chart_id: "vis2d_regression_gallery_chart",
                display_name: "Regression Gallery Baseline",
                chart_kind: "line",
                x_axis_id: "distance_axis",
                y_axis_id: "normalized_response_axis",
                axis_table_id: "vis2d_regression_gallery_axis",
                x_label: "Normalized Distance",
                y_label: "Response",
                x_scale: "linear",
                y_scale: "linear",
                x_limits: Some((-3.0, 3.0)),
                y_limits: Some((-1.1, 1.1)),
                grid_enabled: true,
                legend_enabled: true,
                tick_count: 6,
                aspect_mode: "auto",
                style_archive_id: "vis2d_regression_gallery_styles",
                palette_id: "hala.scientific.2d.default",
                title: "Visual Regression Baseline Gallery",
                summary: "An internal baseline package used to freeze rendering and explanation regressions.",
                interpretation: "The package keeps visual regression assets on the formal chart, axis, style, and description path instead of ad-hoc scripts.",
                scenario: sample.scenario,
                evidence_assets: &["visual_regression_gallery/baseline_gallery"],
                render_strategy_id: sample.render_strategy_id,
                peak_render_time_ms: sample.peak_render_time_ms,
                regression_pass_rate: sample.regression_pass_rate,
                workflow_id: sample.workflow_id,
                reference_profile: workflow.reference_profile,
                public_example: sample.public_example,
                series: vec![
                    VisualizationSeriesArchiveEntry {
                        series_id: "regression_profile",
                        label: "regression profile",
                        color_hex: "#8D99AE",
                        line_style: "solid",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values: x_values.clone(),
                        y_values: profile,
                    },
                    VisualizationSeriesArchiveEntry {
                        series_id: "regression_envelope",
                        label: "regression envelope",
                        color_hex: "#E63946",
                        line_style: "dash",
                        marker: "",
                        line_width: 1.75,
                        marker_size: 5.0,
                        alpha: 1.0,
                        z_index: 0,
                        x_values,
                        y_values: envelope,
                    },
                ],
            }
        }
        _ => {
            return Err(io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization acceptance sample has no native package builder",
            ));
        }
    };
    Ok(package)
}

fn hala_visualization_2d_acceptance_gate_json(gate: &Visualization2DAcceptanceGate) -> String {
    format!(
        concat!(
            "{{",
            "\"gate_id\": \"{}\", ",
            "\"dimension\": \"{}\", ",
            "\"metric_id\": \"{}\", ",
            "\"comparator\": \"{}\", ",
            "\"threshold\": {}, ",
            "\"unit\": \"{}\", ",
            "\"evidence_assets\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(gate.gate_id),
        hala_visualization_2d_json_escape(hala_visualization_2d_gate_dimension_name(
            gate.dimension
        )),
        hala_visualization_2d_json_escape(gate.metric_id),
        hala_visualization_2d_json_escape(gate.comparator),
        hala_visualization_2d_json_number(gate.threshold),
        hala_visualization_2d_json_escape(gate.unit),
        hala_visualization_2d_json_string_array(gate.evidence_assets),
    )
}

fn hala_visualization_2d_dense_descriptor_json(name: &str, values: &[f64]) -> String {
    format!(
        concat!(
            "{{",
            "\"name\": \"{}\", ",
            "\"shape\": [{}], ",
            "\"ndim\": 1, ",
            "\"size\": {}, ",
            "\"dtype\": \"float64\", ",
            "\"strides\": [8], ",
            "\"itemsize\": 8, ",
            "\"nbytes\": {}, ",
            "\"storage_order\": \"row_major\", ",
            "\"contiguous\": true, ",
            "\"writeable\": true, ",
            "\"device_kind\": \"cpu\", ",
            "\"device_id\": 0, ",
            "\"diagnostics\": []",
            "}}"
        ),
        hala_visualization_2d_json_escape(name),
        values.len(),
        values.len(),
        values.len() * 8,
    )
}

fn hala_visualization_2d_series_binding_json(series: &VisualizationSeriesArchiveEntry) -> String {
    let observation_count = series.x_values.len() + series.y_values.len();
    let finite_observation_count = series
        .x_values
        .iter()
        .chain(series.y_values.iter())
        .filter(|value| value.is_finite())
        .count();
    format!(
        concat!(
            "{{",
            "\"series_id\": \"{}\", ",
            "\"label\": \"{}\", ",
            "\"x_descriptor\": {}, ",
            "\"y_descriptor\": {}, ",
            "\"x_values\": {}, ",
            "\"y_values\": {}, ",
            "\"point_count\": {}, ",
            "\"observation_count\": {}, ",
            "\"finite_observation_count\": {}, ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"visualization_result_object_pack/chart_object/series_binding\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(series.series_id),
        hala_visualization_2d_json_escape(series.label),
        hala_visualization_2d_dense_descriptor_json(
            &format!("{}.x", series.series_id),
            &series.x_values
        ),
        hala_visualization_2d_dense_descriptor_json(
            &format!("{}.y", series.series_id),
            &series.y_values
        ),
        hala_visualization_2d_json_number_array(&series.x_values),
        hala_visualization_2d_json_number_array(&series.y_values),
        series.x_values.len(),
        observation_count,
        finite_observation_count,
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_chart_object_json(package: &VisualizationSamplePackage) -> String {
    let packet = visualization_2d_foundation_packet();
    let bindings_json = package
        .series
        .iter()
        .map(hala_visualization_2d_series_binding_json)
        .collect::<Vec<_>>()
        .join(", ");
    format!(
        concat!(
            "{{",
            "\"chart_id\": \"{}\", ",
            "\"display_name\": \"{}\", ",
            "\"chart_kind\": \"{}\", ",
            "\"series_bindings\": [{}], ",
            "\"x_axis_id\": \"{}\", ",
            "\"y_axis_id\": \"{}\", ",
            "\"integration_targets\": {}, ",
            "\"shared_runtime_alignment\": {}, ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"visualization_result_object_pack/chart_object\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.chart_id),
        hala_visualization_2d_json_escape(package.display_name),
        hala_visualization_2d_json_escape(package.chart_kind),
        bindings_json,
        hala_visualization_2d_json_escape(package.x_axis_id),
        hala_visualization_2d_json_escape(package.y_axis_id),
        hala_visualization_2d_json_string_array(packet.integration_targets),
        hala_visualization_2d_json_string_array(packet.runtime_alignment),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_axis_config_table_json(package: &VisualizationSamplePackage) -> String {
    format!(
        concat!(
            "{{",
            "\"axis_table_id\": \"{}\", ",
            "\"x_label\": \"{}\", ",
            "\"y_label\": \"{}\", ",
            "\"x_scale\": \"{}\", ",
            "\"y_scale\": \"{}\", ",
            "\"x_limits\": {}, ",
            "\"y_limits\": {}, ",
            "\"grid_enabled\": {}, ",
            "\"legend_enabled\": {}, ",
            "\"tick_count\": {}, ",
            "\"aspect_mode\": \"{}\", ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"render_scene_cache_pack/axis_config_table\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.axis_table_id),
        hala_visualization_2d_json_escape(package.x_label),
        hala_visualization_2d_json_escape(package.y_label),
        hala_visualization_2d_json_escape(package.x_scale),
        hala_visualization_2d_json_escape(package.y_scale),
        hala_visualization_2d_json_optional_limits(package.x_limits),
        hala_visualization_2d_json_optional_limits(package.y_limits),
        hala_visualization_2d_bool_name(package.grid_enabled),
        hala_visualization_2d_bool_name(package.legend_enabled),
        package.tick_count,
        hala_visualization_2d_json_escape(package.aspect_mode),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_style_archive_json(package: &VisualizationSamplePackage) -> String {
    let entries_json = package
        .series
        .iter()
        .map(|series| {
            format!(
                concat!(
                    "{{",
                    "\"series_id\": \"{}\", ",
                    "\"label\": \"{}\", ",
                    "\"color_hex\": \"{}\", ",
                    "\"line_style\": \"{}\", ",
                    "\"marker\": \"{}\", ",
                    "\"line_width\": {}, ",
                    "\"marker_size\": {}, ",
                    "\"alpha\": {}, ",
                    "\"z_index\": {}",
                    "}}"
                ),
                hala_visualization_2d_json_escape(series.series_id),
                hala_visualization_2d_json_escape(series.label),
                hala_visualization_2d_json_escape(series.color_hex),
                hala_visualization_2d_json_escape(series.line_style),
                hala_visualization_2d_json_escape(series.marker),
                hala_visualization_2d_json_number(series.line_width),
                hala_visualization_2d_json_number(series.marker_size),
                hala_visualization_2d_json_number(series.alpha),
                series.z_index,
            )
        })
        .collect::<Vec<_>>()
        .join(", ");
    format!(
        concat!(
            "{{",
            "\"archive_id\": \"{}\", ",
            "\"palette_id\": \"{}\", ",
            "\"entries\": [{}], ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"render_scene_cache_pack/series_style_archive\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.style_archive_id),
        hala_visualization_2d_json_escape(package.palette_id),
        entries_json,
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_result_description_card_json(
    package: &VisualizationSamplePackage,
) -> String {
    let packet = visualization_2d_foundation_packet();
    format!(
        concat!(
            "{{",
            "\"result_id\": \"{}\", ",
            "\"title\": \"{}\", ",
            "\"summary\": \"{}\", ",
            "\"interpretation\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"evidence_assets\": {}, ",
            "\"runtime_alignment\": {}, ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"visualization_result_object_pack/result_description_card\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.result_id),
        hala_visualization_2d_json_escape(package.title),
        hala_visualization_2d_json_escape(package.summary),
        hala_visualization_2d_json_escape(package.interpretation),
        hala_visualization_2d_json_escape(package.scenario),
        hala_visualization_2d_json_string_array(package.evidence_assets),
        hala_visualization_2d_json_string_array(packet.runtime_alignment),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_result_object_package_json_from_package(
    package: &VisualizationSamplePackage,
) -> String {
    let packet = visualization_2d_foundation_packet();
    format!(
        concat!(
            "{{",
            "\"package_id\": \"{}\", ",
            "\"chart_object\": {}, ",
            "\"axis_config_table\": {}, ",
            "\"style_archive\": {}, ",
            "\"description_card\": {}, ",
            "\"workspace_targets\": {}, ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"visualization_result_object_pack/plot_result_package\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.package_id),
        hala_visualization_2d_chart_object_json(package),
        hala_visualization_2d_axis_config_table_json(package),
        hala_visualization_2d_style_archive_json(package),
        hala_visualization_2d_result_description_card_json(package),
        hala_visualization_2d_json_string_array(packet.integration_targets),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_scene_cache_package_json_from_package(
    package: &VisualizationSamplePackage,
) -> String {
    let packet = visualization_2d_foundation_packet();
    format!(
        concat!(
            "{{",
            "\"cache_id\": \"{}_scene_cache\", ",
            "\"chart_id\": \"{}\", ",
            "\"render_strategy_id\": \"{}\", ",
            "\"allocator_group\": \"visualization_scene_cache\", ",
            "\"object_pool_name\": \"visualization_chart_object_pool\", ",
            "\"workspace_budget_bytes\": 0, ",
            "\"integration_targets\": {}, ",
            "\"diagnostics\": [], ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"render_scene_cache_pack/plot_scene_cache\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.package_id),
        hala_visualization_2d_json_escape(package.chart_id),
        hala_visualization_2d_json_escape(package.render_strategy_id),
        hala_visualization_2d_json_string_array(packet.integration_targets),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_functional_completeness_ratio(
    package: &VisualizationSamplePackage,
) -> f64 {
    let mut object_score = 0.0;
    if !package.series.is_empty() {
        object_score += 1.0;
    }
    if package.tick_count > 0 {
        object_score += 1.0;
    }
    if !package.series.is_empty() {
        object_score += 1.0;
    }
    if !package.title.trim().is_empty() {
        object_score += 1.0;
    }
    (object_score / 4.0_f64).min(package.regression_pass_rate)
}

fn hala_visualization_2d_finite_value_ratio(package: &VisualizationSamplePackage) -> f64 {
    let total = package
        .series
        .iter()
        .map(|series| series.x_values.len() + series.y_values.len())
        .sum::<usize>();
    if total == 0 {
        return 1.0;
    }
    let finite = package
        .series
        .iter()
        .flat_map(|series| series.x_values.iter().chain(series.y_values.iter()))
        .filter(|value| value.is_finite())
        .count();
    finite as f64 / total as f64
}

fn hala_visualization_2d_acceptance_report_json_from_package(
    package: &VisualizationSamplePackage,
) -> String {
    let packet = visualization_2d_foundation_packet();
    let functional_ratio = hala_visualization_2d_functional_completeness_ratio(package);
    let finite_ratio = hala_visualization_2d_finite_value_ratio(package);
    let mut evaluations = Vec::new();
    let mut passed_all = true;

    for gate in packet.acceptance_gates {
        let measured_value = match gate.metric_id {
            "functional_completeness_ratio" => functional_ratio,
            "finite_value_ratio" => finite_ratio,
            "peak_render_time_ms" => package.peak_render_time_ms,
            _ => 0.0,
        };
        let passed = match gate.comparator {
            ">=" => measured_value >= gate.threshold,
            "<=" => measured_value <= gate.threshold,
            _ => false,
        };
        passed_all &= passed;
        evaluations.push(format!(
            "{{\"gate\": {}, \"measured_value\": {}, \"passed\": {}}}",
            hala_visualization_2d_acceptance_gate_json(gate),
            hala_visualization_2d_json_number(measured_value),
            hala_visualization_2d_bool_name(passed),
        ));
    }

    format!(
        concat!(
            "{{",
            "\"package_id\": \"{}\", ",
            "\"evaluations\": [{}], ",
            "\"diagnostics\": [], ",
            "\"passed\": {}, ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"visual_regression_gallery/acceptance_report\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(package.package_id),
        evaluations.join(", "),
        hala_visualization_2d_bool_name(passed_all),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_axis_transform_value(value: f64, scale: &str) -> Option<f64> {
    if !value.is_finite() {
        return None;
    }
    match scale {
        "linear" | "category" => Some(value),
        "log10" => {
            if value <= 0.0 {
                None
            } else {
                Some(value.log10())
            }
        }
        "symlog" => Some(value.signum() * (1.0 + value.abs()).log10()),
        _ => Some(value),
    }
}

fn hala_visualization_2d_axis_inverse_transform(value: f64, scale: &str) -> f64 {
    match scale {
        "linear" | "category" => value,
        "log10" => 10.0_f64.powf(value),
        "symlog" => value.signum() * (10.0_f64.powf(value.abs()) - 1.0),
        _ => value,
    }
}

fn hala_visualization_2d_expanded_limits(values: &[f64]) -> (f64, f64) {
    let finite = values
        .iter()
        .copied()
        .filter(|value| value.is_finite())
        .collect::<Vec<_>>();
    if finite.is_empty() {
        return (0.0, 1.0);
    }
    let minimum = finite
        .iter()
        .copied()
        .fold(f64::INFINITY, |acc, value| acc.min(value));
    let maximum = finite
        .iter()
        .copied()
        .fold(f64::NEG_INFINITY, |acc, value| acc.max(value));
    if minimum == maximum {
        let padding = if minimum == 0.0 {
            1.0
        } else {
            minimum.abs() * 0.05
        };
        return (minimum - padding, maximum + padding);
    }
    let padding = (maximum - minimum) * 0.05;
    (minimum - padding, maximum + padding)
}

fn hala_visualization_2d_resolved_axis_limits(
    package: &VisualizationSamplePackage,
    axis: char,
) -> (f64, f64) {
    let (explicit_limits, scale) = if axis == 'x' {
        (package.x_limits, package.x_scale)
    } else {
        (package.y_limits, package.y_scale)
    };

    if let Some((lower, upper)) = explicit_limits {
        if let (Some(transformed_lower), Some(transformed_upper)) = (
            hala_visualization_2d_axis_transform_value(lower, scale),
            hala_visualization_2d_axis_transform_value(upper, scale),
        ) {
            if transformed_lower < transformed_upper {
                return (transformed_lower, transformed_upper);
            }
        }
    }

    let transformed = package
        .series
        .iter()
        .flat_map(|series| {
            let values = if axis == 'x' {
                &series.x_values
            } else {
                &series.y_values
            };
            values
                .iter()
                .filter_map(|value| hala_visualization_2d_axis_transform_value(*value, scale))
                .collect::<Vec<_>>()
        })
        .collect::<Vec<_>>();

    hala_visualization_2d_expanded_limits(&transformed)
}

fn hala_visualization_2d_trimmed_decimal(value: f64) -> String {
    let mut text = format!("{value:.3}");
    while text.contains('.') && text.ends_with('0') {
        text.pop();
    }
    if text.ends_with('.') {
        text.pop();
    }
    if text.is_empty() {
        "0".to_string()
    } else {
        text
    }
}

fn hala_visualization_2d_axis_tick_values(
    minimum: f64,
    maximum: f64,
    scale: &str,
    tick_count: usize,
) -> (Vec<f64>, Vec<String>) {
    let count = tick_count.max(2);
    if scale == "log10" {
        let start = minimum.floor() as i32;
        let end = maximum.ceil() as i32;
        let ticks = (start..=end).map(|value| value as f64).collect::<Vec<_>>();
        let labels = ticks
            .iter()
            .map(|value| format!("1e{}", *value as i32))
            .collect::<Vec<_>>();
        return (ticks, labels);
    }

    let ticks = (0..count)
        .map(|index| minimum + ((maximum - minimum) * index as f64 / (count - 1) as f64))
        .collect::<Vec<_>>();
    let labels = ticks
        .iter()
        .map(|value| {
            hala_visualization_2d_trimmed_decimal(hala_visualization_2d_axis_inverse_transform(
                *value, scale,
            ))
        })
        .collect::<Vec<_>>();
    (ticks, labels)
}

fn hala_visualization_2d_project_svg_point(
    x_value: f64,
    y_value: f64,
    x_scale: &str,
    y_scale: &str,
    x_limits: (f64, f64),
    y_limits: (f64, f64),
    plot_left: f64,
    plot_top: f64,
    plot_width: f64,
    plot_height: f64,
) -> Option<(f64, f64)> {
    let x_projected = hala_visualization_2d_axis_transform_value(x_value, x_scale)?;
    let y_projected = hala_visualization_2d_axis_transform_value(y_value, y_scale)?;
    if x_limits.0 == x_limits.1 || y_limits.0 == y_limits.1 {
        return None;
    }
    let x_ratio = (x_projected - x_limits.0) / (x_limits.1 - x_limits.0);
    let y_ratio = (y_projected - y_limits.0) / (y_limits.1 - y_limits.0);
    let x_screen = plot_left + (x_ratio * plot_width);
    let y_screen = plot_top + plot_height - (y_ratio * plot_height);
    Some((x_screen, y_screen))
}

fn hala_visualization_2d_svg_baseline_y(
    y_limits: (f64, f64),
    y_scale: &str,
    plot_top: f64,
    plot_height: f64,
) -> f64 {
    if let Some(zero_value) = hala_visualization_2d_axis_transform_value(0.0, y_scale) {
        if y_limits.0 <= zero_value && y_limits.1 >= zero_value && y_limits.1 > y_limits.0 {
            return plot_top + plot_height
                - ((zero_value - y_limits.0) / (y_limits.1 - y_limits.0) * plot_height);
        }
    }
    plot_top + plot_height
}

fn hala_visualization_2d_svg_dasharray(line_style: &str) -> &'static str {
    match line_style {
        "dash" => "8 6",
        "dot" => "2 4",
        "dash_dot" => "10 4 2 4",
        _ => "",
    }
}

fn hala_visualization_2d_preview_svg_from_package(package: &VisualizationSamplePackage) -> String {
    let x_limits = hala_visualization_2d_resolved_axis_limits(package, 'x');
    let y_limits = hala_visualization_2d_resolved_axis_limits(package, 'y');
    let canvas_width = 1080.0;
    let canvas_height = 720.0;
    let plot_left = 88.0;
    let plot_top = 56.0;
    let plot_bottom = 88.0;
    let info_panel_width = 296.0;
    let plot_right_margin = 44.0;
    let plot_width = canvas_width - plot_left - plot_right_margin - info_panel_width;
    let plot_height = canvas_height - plot_top - plot_bottom;
    let plot_right = plot_left + plot_width;
    let plot_bottom_edge = plot_top + plot_height;
    let info_left = plot_right + 28.0;
    let (x_ticks, x_labels) = hala_visualization_2d_axis_tick_values(
        x_limits.0,
        x_limits.1,
        package.x_scale,
        package.tick_count,
    );
    let (y_ticks, y_labels) = hala_visualization_2d_axis_tick_values(
        y_limits.0,
        y_limits.1,
        package.y_scale,
        package.tick_count,
    );

    let mut svg = vec![
        format!(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{}\" height=\"{}\" viewBox=\"0 0 {} {}\">",
            canvas_width as i32,
            canvas_height as i32,
            canvas_width as i32,
            canvas_height as i32
        ),
        "<rect width=\"100%\" height=\"100%\" fill=\"#fbfaf5\"/>".to_string(),
        format!(
            "<rect x=\"{plot_left:.2}\" y=\"{plot_top:.2}\" width=\"{plot_width:.2}\" height=\"{plot_height:.2}\" rx=\"18\" fill=\"#fffdf8\" stroke=\"#d7d1c4\" stroke-width=\"1.2\"/>"
        ),
        format!(
            "<rect x=\"{info_left:.2}\" y=\"{plot_top:.2}\" width=\"{:.2}\" height=\"{plot_height:.2}\" rx=\"18\" fill=\"#f1ede2\" stroke=\"#d7d1c4\" stroke-width=\"1.0\"/>",
            info_panel_width - 18.0
        ),
        format!(
            "<text x=\"{plot_left:.2}\" y=\"32\" font-size=\"24\" font-weight=\"700\" fill=\"#2b2620\">{}</text>",
            hala_visualization_2d_svg_escape(package.title)
        ),
        format!(
            "<text x=\"{plot_left:.2}\" y=\"50\" font-size=\"12\" fill=\"#6d6354\">{}</text>",
            hala_visualization_2d_svg_escape(package.display_name)
        ),
    ];

    for (tick, label) in x_ticks.iter().zip(x_labels.iter()) {
        let x_screen = plot_left + (((tick - x_limits.0) / (x_limits.1 - x_limits.0)) * plot_width);
        if package.grid_enabled {
            svg.push(format!(
                "<line x1=\"{x_screen:.2}\" y1=\"{plot_top:.2}\" x2=\"{x_screen:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>"
            ));
        }
        svg.push(format!(
            "<text x=\"{x_screen:.2}\" y=\"{:.2}\" font-size=\"11\" text-anchor=\"middle\" fill=\"#665d50\">{}</text>",
            plot_bottom_edge + 24.0,
            hala_visualization_2d_svg_escape(label)
        ));
    }

    for (tick, label) in y_ticks.iter().zip(y_labels.iter()) {
        let y_screen = plot_top + plot_height
            - (((tick - y_limits.0) / (y_limits.1 - y_limits.0)) * plot_height);
        if package.grid_enabled {
            svg.push(format!(
                "<line x1=\"{plot_left:.2}\" y1=\"{y_screen:.2}\" x2=\"{plot_right:.2}\" y2=\"{y_screen:.2}\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>"
            ));
        }
        svg.push(format!(
            "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"11\" text-anchor=\"end\" fill=\"#665d50\">{}</text>",
            plot_left - 12.0,
            y_screen + 4.0,
            hala_visualization_2d_svg_escape(label)
        ));
    }

    svg.push(format!(
        "<line x1=\"{plot_left:.2}\" y1=\"{plot_bottom_edge:.2}\" x2=\"{plot_right:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#3b352d\" stroke-width=\"1.4\"/>"
    ));
    svg.push(format!(
        "<line x1=\"{plot_left:.2}\" y1=\"{plot_top:.2}\" x2=\"{plot_left:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#3b352d\" stroke-width=\"1.4\"/>"
    ));
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"14\" text-anchor=\"middle\" fill=\"#2f2922\">{}</text>",
        plot_left + (plot_width / 2.0),
        canvas_height - 28.0,
        hala_visualization_2d_svg_escape(package.x_label)
    ));
    let y_axis_center = plot_top + (plot_height / 2.0);
    svg.push(format!(
        "<text x=\"24\" y=\"{y_axis_center:.2}\" font-size=\"14\" text-anchor=\"middle\" transform=\"rotate(-90 24 {y_axis_center:.2})\" fill=\"#2f2922\">{}</text>",
        hala_visualization_2d_svg_escape(package.y_label)
    ));

    for series in &package.series {
        let projected_points = series
            .x_values
            .iter()
            .zip(series.y_values.iter())
            .filter_map(|(x_value, y_value)| {
                hala_visualization_2d_project_svg_point(
                    *x_value,
                    *y_value,
                    package.x_scale,
                    package.y_scale,
                    x_limits,
                    y_limits,
                    plot_left,
                    plot_top,
                    plot_width,
                    plot_height,
                )
            })
            .collect::<Vec<_>>();
        if projected_points.is_empty() {
            continue;
        }
        let point_text = projected_points
            .iter()
            .map(|(x_screen, y_screen)| format!("{x_screen:.2},{y_screen:.2}"))
            .collect::<Vec<_>>()
            .join(" ");
        let is_line = package.chart_kind == "line";
        let is_scatter = package.chart_kind == "scatter";
        let is_bar = package.chart_kind == "bar" || package.chart_kind == "histogram";
        let is_stem = is_line && series.line_style == "stem";
        let dasharray = hala_visualization_2d_svg_dasharray(series.line_style);

        if is_bar {
            let baseline_y =
                hala_visualization_2d_svg_baseline_y(y_limits, package.y_scale, plot_top, plot_height);
            let bar_width = (plot_width / (series.x_values.len().max(1) as f64 * 1.8)).max(3.0);
            for (x_screen, y_screen) in projected_points.iter().copied() {
                svg.push(format!(
                    "<rect x=\"{:.2}\" y=\"{:.2}\" width=\"{bar_width:.2}\" height=\"{:.2}\" fill=\"{}\" opacity=\"{:.2}\"/>",
                    x_screen - (bar_width / 2.0),
                    y_screen.min(baseline_y),
                    (baseline_y - y_screen).abs().max(1.0),
                    hala_visualization_2d_svg_escape(series.color_hex),
                    series.alpha.clamp(0.0, 1.0),
                ));
            }
        } else if is_line || is_scatter {
            if is_stem {
                let baseline_y =
                    hala_visualization_2d_svg_baseline_y(y_limits, package.y_scale, plot_top, plot_height);
                for (x_screen, y_screen) in projected_points.iter().copied() {
                    svg.push(format!(
                        "<line x1=\"{x_screen:.2}\" y1=\"{baseline_y:.2}\" x2=\"{x_screen:.2}\" y2=\"{y_screen:.2}\" stroke=\"{}\" stroke-width=\"{:.2}\" opacity=\"{:.2}\"/>",
                        hala_visualization_2d_svg_escape(series.color_hex),
                        series.line_width.max(1.0),
                        series.alpha.clamp(0.0, 1.0),
                    ));
                }
            } else if is_line {
                let mut polyline = format!(
                    "<polyline fill=\"none\" stroke=\"{}\" stroke-width=\"{:.2}\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"{:.2}\" ",
                    hala_visualization_2d_svg_escape(series.color_hex),
                    series.line_width.max(1.0),
                    series.alpha.clamp(0.0, 1.0),
                );
                if !dasharray.is_empty() {
                    let _ = write!(&mut polyline, "stroke-dasharray=\"{dasharray}\" ");
                }
                let _ = write!(&mut polyline, "points=\"{point_text}\"/>");
                svg.push(polyline);
            }

            for (x_screen, y_screen) in projected_points {
                svg.push(format!(
                    "<circle cx=\"{x_screen:.2}\" cy=\"{y_screen:.2}\" r=\"{:.2}\" fill=\"{}\" opacity=\"{:.2}\"/>",
                    (series.marker_size * 0.45).max(1.4),
                    hala_visualization_2d_svg_escape(series.color_hex),
                    series.alpha.clamp(0.0, 1.0),
                ));
            }
        } else {
            let mut polyline = format!(
                "<polyline fill=\"none\" stroke=\"{}\" stroke-width=\"{:.2}\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"{:.2}\" ",
                hala_visualization_2d_svg_escape(series.color_hex),
                series.line_width.max(1.0),
                series.alpha.clamp(0.0, 1.0),
            );
            if !dasharray.is_empty() {
                let _ = write!(&mut polyline, "stroke-dasharray=\"{dasharray}\" ");
            }
            let _ = write!(&mut polyline, "points=\"{point_text}\"/>");
            svg.push(polyline);
        }
    }

    let scenario_line = format!("Scenario: {}", package.scenario);
    let workspace_line = "Workspace: desktop_shell.workspace, task_scheduler, project_space";
    let summary_lines = [
        package.summary,
        package.interpretation,
        scenario_line.as_str(),
        workspace_line,
    ];
    for (index, line) in summary_lines.iter().enumerate() {
        svg.push(format!(
            "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"12\" fill=\"#433b31\">{}</text>",
            info_left + 18.0,
            92.0 + (index as f64 * 22.0),
            hala_visualization_2d_svg_escape(line)
        ));
    }

    if package.legend_enabled {
        let legend_top = 214.0;
        for (index, series) in package.series.iter().enumerate() {
            let y_line = legend_top + (index as f64 * 24.0);
            svg.push(format!(
                "<line x1=\"{:.2}\" y1=\"{y_line:.2}\" x2=\"{:.2}\" y2=\"{y_line:.2}\" stroke=\"{}\" stroke-width=\"3\"/>",
                info_left + 18.0,
                info_left + 46.0,
                hala_visualization_2d_svg_escape(series.color_hex)
            ));
            svg.push(format!(
                "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"12\" fill=\"#433b31\">{}</text>",
                info_left + 56.0,
                y_line + 4.0,
                hala_visualization_2d_svg_escape(series.label)
            ));
        }
    }

    let evidence_top = (plot_bottom_edge - 18.0).min(438.0);
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"{evidence_top:.2}\" font-size=\"12\" font-weight=\"700\" fill=\"#2f2922\">Evidence Assets</text>",
        info_left + 18.0
    ));
    for (index, asset) in package.evidence_assets.iter().enumerate() {
        svg.push(format!(
            "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"11\" fill=\"#665d50\">{}</text>",
            info_left + 18.0,
            evidence_top + 20.0 + (index as f64 * 18.0),
            hala_visualization_2d_svg_escape(asset)
        ));
    }

    svg.push("</svg>".to_string());
    svg.join("\n")
}

fn hala_visualization_2d_series_binding_json_typed(
    series: &Visualization2DSeriesBinding,
) -> String {
    format!(
        concat!(
            "{{",
            "\"series_id\": \"{}\", ",
            "\"label\": \"{}\", ",
            "\"x_descriptor\": {}, ",
            "\"y_descriptor\": {}, ",
            "\"x_values\": {}, ",
            "\"y_values\": {}, ",
            "\"point_count\": {}, ",
            "\"observation_count\": {}, ",
            "\"finite_observation_count\": {}, ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": 1, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&series.series_id),
        hala_visualization_2d_json_escape(&series.label),
        hala_visualization_2d_dense_descriptor_json(
            &format!("{}.x", series.series_id),
            &series.x_values
        ),
        hala_visualization_2d_dense_descriptor_json(
            &format!("{}.y", series.series_id),
            &series.y_values
        ),
        hala_visualization_2d_json_number_array(&series.x_values),
        hala_visualization_2d_json_number_array(&series.y_values),
        series.point_count,
        series.observation_count,
        series.finite_observation_count,
        hala_visualization_2d_diagnostics_json(&series.diagnostics),
        hala_visualization_2d_json_escape(series.version_tag),
        hala_visualization_2d_json_escape(&series.asset_path),
    )
}

fn hala_visualization_2d_chart_object_json_typed(
    chart_object: &Visualization2DChartObject,
) -> String {
    let bindings_json = chart_object
        .series
        .iter()
        .map(hala_visualization_2d_series_binding_json_typed)
        .collect::<Vec<_>>()
        .join(", ");
    format!(
        concat!(
            "{{",
            "\"chart_id\": \"{}\", ",
            "\"display_name\": \"{}\", ",
            "\"chart_kind\": \"{}\", ",
            "\"series_bindings\": [{}], ",
            "\"x_axis_id\": \"{}\", ",
            "\"y_axis_id\": \"{}\", ",
            "\"integration_targets\": {}, ",
            "\"shared_runtime_alignment\": {}, ",
            "\"diagnostic_tags\": {}, ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&chart_object.chart_id),
        hala_visualization_2d_json_escape(&chart_object.display_name),
        hala_visualization_2d_json_escape(hala_visualization_2d_plot_kind_name(
            chart_object.plot_kind
        )),
        bindings_json,
        hala_visualization_2d_json_escape(&chart_object.x_axis_id),
        hala_visualization_2d_json_escape(&chart_object.y_axis_id),
        hala_visualization_2d_json_string_array(&chart_object.integration_targets),
        hala_visualization_2d_json_string_array(&chart_object.shared_runtime_alignment),
        hala_visualization_2d_json_string_array(&chart_object.diagnostic_tags),
        hala_visualization_2d_diagnostics_json(&chart_object.diagnostics),
        chart_object.schema_version,
        hala_visualization_2d_json_escape(chart_object.version_tag),
        hala_visualization_2d_json_escape(&chart_object.asset_path),
    )
}

fn hala_visualization_2d_axis_config_table_json_typed(
    axis_config_table: &Visualization2DAxisConfigTable,
) -> String {
    format!(
        concat!(
            "{{",
            "\"axis_table_id\": \"{}\", ",
            "\"x_label\": \"{}\", ",
            "\"y_label\": \"{}\", ",
            "\"x_scale\": \"{}\", ",
            "\"y_scale\": \"{}\", ",
            "\"x_limits\": {}, ",
            "\"y_limits\": {}, ",
            "\"grid_enabled\": {}, ",
            "\"legend_enabled\": {}, ",
            "\"tick_count\": {}, ",
            "\"aspect_mode\": \"{}\", ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&axis_config_table.axis_table_id),
        hala_visualization_2d_json_escape(&axis_config_table.x_label),
        hala_visualization_2d_json_escape(&axis_config_table.y_label),
        hala_visualization_2d_json_escape(hala_visualization_2d_axis_scale_name(
            axis_config_table.x_scale
        )),
        hala_visualization_2d_json_escape(hala_visualization_2d_axis_scale_name(
            axis_config_table.y_scale
        )),
        hala_visualization_2d_json_optional_limits(axis_config_table.x_limits),
        hala_visualization_2d_json_optional_limits(axis_config_table.y_limits),
        hala_visualization_2d_bool_name(axis_config_table.grid_enabled),
        hala_visualization_2d_bool_name(axis_config_table.legend_enabled),
        axis_config_table.tick_count,
        hala_visualization_2d_json_escape(&axis_config_table.aspect_mode),
        hala_visualization_2d_diagnostics_json(&axis_config_table.diagnostics),
        axis_config_table.schema_version,
        hala_visualization_2d_json_escape(axis_config_table.version_tag),
        hala_visualization_2d_json_escape(&axis_config_table.asset_path),
    )
}

fn hala_visualization_2d_style_entry_json_typed(entry: &Visualization2DSeriesStyleEntry) -> String {
    format!(
        concat!(
            "{{",
            "\"series_id\": \"{}\", ",
            "\"label\": \"{}\", ",
            "\"color_hex\": \"{}\", ",
            "\"line_style\": \"{}\", ",
            "\"marker\": \"{}\", ",
            "\"line_width\": {}, ",
            "\"marker_size\": {}, ",
            "\"alpha\": {}, ",
            "\"z_index\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(&entry.series_id),
        hala_visualization_2d_json_escape(&entry.label),
        hala_visualization_2d_json_escape(&entry.color_hex),
        hala_visualization_2d_json_escape(hala_visualization_2d_line_style_name(entry.line_style)),
        hala_visualization_2d_json_escape(&entry.marker),
        hala_visualization_2d_json_number(entry.line_width),
        hala_visualization_2d_json_number(entry.marker_size),
        hala_visualization_2d_json_number(entry.alpha),
        entry.z_index,
    )
}

fn hala_visualization_2d_style_archive_json_typed(
    style_archive: &Visualization2DSeriesStyleArchive,
) -> String {
    let entries_json = style_archive
        .entries
        .iter()
        .map(hala_visualization_2d_style_entry_json_typed)
        .collect::<Vec<_>>()
        .join(", ");
    format!(
        concat!(
            "{{",
            "\"archive_id\": \"{}\", ",
            "\"palette_id\": \"{}\", ",
            "\"entries\": [{}], ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&style_archive.archive_id),
        hala_visualization_2d_json_escape(&style_archive.palette_id),
        entries_json,
        hala_visualization_2d_diagnostics_json(&style_archive.diagnostics),
        style_archive.schema_version,
        hala_visualization_2d_json_escape(style_archive.version_tag),
        hala_visualization_2d_json_escape(&style_archive.asset_path),
    )
}

fn hala_visualization_2d_result_description_card_json_typed(
    description_card: &Visualization2DResultDescriptionCard,
) -> String {
    format!(
        concat!(
            "{{",
            "\"result_id\": \"{}\", ",
            "\"title\": \"{}\", ",
            "\"summary\": \"{}\", ",
            "\"interpretation\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"evidence_assets\": {}, ",
            "\"runtime_alignment\": {}, ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&description_card.result_id),
        hala_visualization_2d_json_escape(&description_card.title),
        hala_visualization_2d_json_escape(&description_card.summary),
        hala_visualization_2d_json_escape(&description_card.interpretation),
        hala_visualization_2d_json_escape(&description_card.scenario),
        hala_visualization_2d_json_string_array(&description_card.evidence_assets),
        hala_visualization_2d_json_string_array(&description_card.runtime_alignment),
        hala_visualization_2d_diagnostics_json(&description_card.diagnostics),
        description_card.schema_version,
        hala_visualization_2d_json_escape(description_card.version_tag),
        hala_visualization_2d_json_escape(&description_card.asset_path),
    )
}

fn hala_visualization_2d_result_object_package_json_typed(
    package: &Visualization2DResultObjectPackage,
) -> String {
    format!(
        concat!(
            "{{",
            "\"package_id\": \"{}\", ",
            "\"chart_object\": {}, ",
            "\"axis_config_table\": {}, ",
            "\"style_archive\": {}, ",
            "\"description_card\": {}, ",
            "\"workspace_targets\": {}, ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\", ",
            "\"status\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&package.package_id),
        hala_visualization_2d_chart_object_json_typed(&package.chart_object),
        hala_visualization_2d_axis_config_table_json_typed(&package.axis_config_table),
        hala_visualization_2d_style_archive_json_typed(&package.style_archive),
        hala_visualization_2d_result_description_card_json_typed(&package.description_card),
        hala_visualization_2d_json_string_array(&package.workspace_targets),
        hala_visualization_2d_diagnostics_json(&package.diagnostics),
        package.schema_version,
        hala_visualization_2d_json_escape(package.version_tag),
        hala_visualization_2d_json_escape(&package.asset_path),
        hala_visualization_2d_json_escape(hala_visualization_2d_status_name(package.status)),
    )
}

fn hala_visualization_2d_scene_cache_package_json_typed(
    scene_cache_package: &Visualization2DSceneCachePackage,
) -> String {
    format!(
        concat!(
            "{{",
            "\"cache_id\": \"{}\", ",
            "\"chart_id\": \"{}\", ",
            "\"render_strategy_id\": \"{}\", ",
            "\"allocator_group\": \"{}\", ",
            "\"object_pool_name\": \"{}\", ",
            "\"workspace_budget_bytes\": {}, ",
            "\"integration_targets\": {}, ",
            "\"diagnostics\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&scene_cache_package.cache_id),
        hala_visualization_2d_json_escape(&scene_cache_package.chart_id),
        hala_visualization_2d_json_escape(&scene_cache_package.render_strategy_id),
        hala_visualization_2d_json_escape(&scene_cache_package.allocator_group),
        hala_visualization_2d_json_escape(&scene_cache_package.object_pool_name),
        scene_cache_package.workspace_budget_bytes,
        hala_visualization_2d_json_string_array(&scene_cache_package.integration_targets),
        hala_visualization_2d_diagnostics_json(&scene_cache_package.diagnostics),
        scene_cache_package.schema_version,
        hala_visualization_2d_json_escape(scene_cache_package.version_tag),
        hala_visualization_2d_json_escape(&scene_cache_package.asset_path),
    )
}

fn hala_visualization_2d_acceptance_report_json_typed(
    acceptance_report: &Visualization2DAcceptanceReport,
) -> String {
    let evaluations_json = acceptance_report
        .evaluations
        .iter()
        .map(|evaluation| {
            format!(
                "{{\"gate\": {}, \"measured_value\": {}, \"passed\": {}}}",
                hala_visualization_2d_acceptance_gate_json(&evaluation.gate),
                hala_visualization_2d_json_number(evaluation.measured_value),
                hala_visualization_2d_bool_name(evaluation.passed),
            )
        })
        .collect::<Vec<_>>()
        .join(", ");
    format!(
        concat!(
            "{{",
            "\"package_id\": \"{}\", ",
            "\"evaluations\": [{}], ",
            "\"diagnostics\": {}, ",
            "\"passed\": {}, ",
            "\"schema_version\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&acceptance_report.package_id),
        evaluations_json,
        hala_visualization_2d_diagnostics_json(&acceptance_report.diagnostics),
        hala_visualization_2d_bool_name(acceptance_report.passed),
        acceptance_report.schema_version,
        hala_visualization_2d_json_escape(acceptance_report.version_tag),
        hala_visualization_2d_json_escape(&acceptance_report.asset_path),
    )
}

fn hala_visualization_2d_gallery_entry_json_typed(
    package: &Visualization2DResultObjectPackage,
    has_acceptance_report: bool,
) -> String {
    let acceptance_report_asset = if has_acceptance_report {
        "\"visual_regression_gallery/acceptance_report.json\"".to_string()
    } else {
        "null".to_string()
    };
    format!(
        concat!(
            "{{",
            "\"object_type\": \"hala.visualization_2d_gallery_entry\", ",
            "\"version_tag\": \"{}\", ",
            "\"package_id\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"title\": \"{}\", ",
            "\"preview_asset\": \"visual_regression_gallery/plot_preview.svg\", ",
            "\"template_validation_asset\": \"validation/template_validation_report.json\", ",
            "\"workspace_targets\": {}, ",
            "\"evidence_assets\": {}, ",
            "\"acceptance_report_asset\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
        hala_visualization_2d_json_escape(&package.package_id),
        hala_visualization_2d_json_escape(&package.description_card.scenario),
        hala_visualization_2d_json_escape(&package.description_card.title),
        hala_visualization_2d_json_string_array(&package.workspace_targets),
        hala_visualization_2d_json_string_array(&package.description_card.evidence_assets),
        acceptance_report_asset,
    )
}

fn hala_visualization_2d_template_validation_report_json(
    report: &VisualizationTemplateValidationReport,
) -> String {
    format!(
        concat!(
            "{{",
            "\"package_id\": \"{}\", ",
            "\"template_asset\": \"{}\", ",
            "\"validated_template_ids\": {}, ",
            "\"missing_fields\": {}, ",
            "\"contract_mismatches\": {}, ",
            "\"passed\": {}, ",
            "\"diagnostics\": {}, ",
            "\"version_tag\": \"{}\", ",
            "\"asset_path\": \"{}\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(&report.package_id),
        hala_visualization_2d_json_escape(&report.template_asset),
        hala_visualization_2d_json_string_array(&report.validated_template_ids),
        hala_visualization_2d_json_string_array_map_owned(&report.missing_fields),
        hala_visualization_2d_json_string_array_map_owned(&report.contract_mismatches),
        hala_visualization_2d_bool_name(report.passed),
        hala_visualization_2d_diagnostics_json(&report.diagnostics),
        hala_visualization_2d_json_escape(&report.version_tag),
        hala_visualization_2d_json_escape(&report.asset_path),
    )
}

fn hala_visualization_2d_find_style_entry_typed<'a>(
    style_archive: &'a Visualization2DSeriesStyleArchive,
    series_id: &str,
) -> Option<&'a Visualization2DSeriesStyleEntry> {
    style_archive
        .entries
        .iter()
        .find(|entry| entry.series_id == series_id)
}

fn hala_visualization_2d_resolved_axis_limits_typed(
    package: &Visualization2DResultObjectPackage,
    axis: char,
) -> (f64, f64) {
    let (explicit_limits, scale) = if axis == 'x' {
        (
            package.axis_config_table.x_limits,
            hala_visualization_2d_axis_scale_name(package.axis_config_table.x_scale),
        )
    } else {
        (
            package.axis_config_table.y_limits,
            hala_visualization_2d_axis_scale_name(package.axis_config_table.y_scale),
        )
    };

    if let Some((lower, upper)) = explicit_limits {
        if let (Some(transformed_lower), Some(transformed_upper)) = (
            hala_visualization_2d_axis_transform_value(lower, scale),
            hala_visualization_2d_axis_transform_value(upper, scale),
        ) {
            if transformed_lower < transformed_upper {
                return (transformed_lower, transformed_upper);
            }
        }
    }

    let transformed = package
        .chart_object
        .series
        .iter()
        .flat_map(|series| {
            let values = if axis == 'x' {
                &series.x_values
            } else {
                &series.y_values
            };
            values
                .iter()
                .filter_map(|value| hala_visualization_2d_axis_transform_value(*value, scale))
                .collect::<Vec<_>>()
        })
        .collect::<Vec<_>>();

    hala_visualization_2d_expanded_limits(&transformed)
}

fn hala_visualization_2d_preview_svg_from_result_object_package(
    package: &Visualization2DResultObjectPackage,
) -> String {
    let x_scale = hala_visualization_2d_axis_scale_name(package.axis_config_table.x_scale);
    let y_scale = hala_visualization_2d_axis_scale_name(package.axis_config_table.y_scale);
    let x_limits = hala_visualization_2d_resolved_axis_limits_typed(package, 'x');
    let y_limits = hala_visualization_2d_resolved_axis_limits_typed(package, 'y');
    let canvas_width = 1080.0;
    let canvas_height = 720.0;
    let plot_left = 88.0;
    let plot_top = 56.0;
    let plot_bottom = 88.0;
    let info_panel_width = 296.0;
    let plot_right_margin = 44.0;
    let plot_width = canvas_width - plot_left - plot_right_margin - info_panel_width;
    let plot_height = canvas_height - plot_top - plot_bottom;
    let plot_right = plot_left + plot_width;
    let plot_bottom_edge = plot_top + plot_height;
    let info_left = plot_right + 28.0;
    let evidence_top = 384.0;
    let (x_ticks, x_labels) = hala_visualization_2d_axis_tick_values(
        x_limits.0,
        x_limits.1,
        x_scale,
        package.axis_config_table.tick_count,
    );
    let (y_ticks, y_labels) = hala_visualization_2d_axis_tick_values(
        y_limits.0,
        y_limits.1,
        y_scale,
        package.axis_config_table.tick_count,
    );

    let mut svg = vec![
        format!(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{}\" height=\"{}\" viewBox=\"0 0 {} {}\">",
            canvas_width as i32,
            canvas_height as i32,
            canvas_width as i32,
            canvas_height as i32
        ),
        "<rect width=\"100%\" height=\"100%\" fill=\"#fbfaf5\"/>".to_string(),
        format!(
            "<rect x=\"{plot_left:.2}\" y=\"{plot_top:.2}\" width=\"{plot_width:.2}\" height=\"{plot_height:.2}\" rx=\"18\" fill=\"#fffdf8\" stroke=\"#d7d1c4\" stroke-width=\"1.2\"/>"
        ),
        format!(
            "<rect x=\"{info_left:.2}\" y=\"{plot_top:.2}\" width=\"{:.2}\" height=\"{plot_height:.2}\" rx=\"18\" fill=\"#f1ede2\" stroke=\"#d7d1c4\" stroke-width=\"1.0\"/>",
            info_panel_width - 18.0
        ),
        format!(
            "<text x=\"{plot_left:.2}\" y=\"32\" font-size=\"24\" font-weight=\"700\" fill=\"#2b2620\">{}</text>",
            hala_visualization_2d_svg_escape(&package.description_card.title)
        ),
        format!(
            "<text x=\"{plot_left:.2}\" y=\"50\" font-size=\"12\" fill=\"#6d6354\">{}</text>",
            hala_visualization_2d_svg_escape(&package.chart_object.display_name)
        ),
    ];

    for (tick, label) in x_ticks.iter().zip(x_labels.iter()) {
        let x_screen = plot_left + (((tick - x_limits.0) / (x_limits.1 - x_limits.0)) * plot_width);
        if package.axis_config_table.grid_enabled {
            svg.push(format!(
                "<line x1=\"{x_screen:.2}\" y1=\"{plot_top:.2}\" x2=\"{x_screen:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>"
            ));
        }
        svg.push(format!(
            "<line x1=\"{x_screen:.2}\" y1=\"{plot_bottom_edge:.2}\" x2=\"{x_screen:.2}\" y2=\"{:.2}\" stroke=\"#8c826f\" stroke-width=\"1.2\"/>",
            plot_bottom_edge + 8.0
        ));
        svg.push(format!(
            "<text x=\"{x_screen:.2}\" y=\"{:.2}\" text-anchor=\"middle\" font-size=\"11\" fill=\"#5c5448\">{}</text>",
            plot_bottom_edge + 24.0,
            hala_visualization_2d_svg_escape(label)
        ));
    }

    for (tick, label) in y_ticks.iter().zip(y_labels.iter()) {
        let y_screen = plot_top + plot_height
            - (((tick - y_limits.0) / (y_limits.1 - y_limits.0)) * plot_height);
        if package.axis_config_table.grid_enabled {
            svg.push(format!(
                "<line x1=\"{plot_left:.2}\" y1=\"{y_screen:.2}\" x2=\"{plot_right:.2}\" y2=\"{y_screen:.2}\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>"
            ));
        }
        svg.push(format!(
            "<line x1=\"{:.2}\" y1=\"{y_screen:.2}\" x2=\"{plot_left:.2}\" y2=\"{y_screen:.2}\" stroke=\"#8c826f\" stroke-width=\"1.2\"/>",
            plot_left - 8.0
        ));
        svg.push(format!(
            "<text x=\"{:.2}\" y=\"{:.2}\" text-anchor=\"end\" font-size=\"11\" fill=\"#5c5448\">{}</text>",
            plot_left - 12.0,
            y_screen + 4.0,
            hala_visualization_2d_svg_escape(label)
        ));
    }

    svg.push(format!(
        "<line x1=\"{plot_left:.2}\" y1=\"{plot_bottom_edge:.2}\" x2=\"{plot_right:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#8c826f\" stroke-width=\"1.4\"/>"
    ));
    svg.push(format!(
        "<line x1=\"{plot_left:.2}\" y1=\"{plot_top:.2}\" x2=\"{plot_left:.2}\" y2=\"{plot_bottom_edge:.2}\" stroke=\"#8c826f\" stroke-width=\"1.4\"/>"
    ));
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"{:.2}\" text-anchor=\"middle\" font-size=\"12\" font-weight=\"600\" fill=\"#40382d\">{}</text>",
        plot_left + (plot_width / 2.0),
        canvas_height - 28.0,
        hala_visualization_2d_svg_escape(&package.axis_config_table.x_label)
    ));
    svg.push(format!(
        "<text x=\"28\" y=\"{:.2}\" text-anchor=\"middle\" font-size=\"12\" font-weight=\"600\" fill=\"#40382d\" transform=\"rotate(-90 28,{:.2})\">{}</text>",
        plot_top + (plot_height / 2.0),
        plot_top + (plot_height / 2.0),
        hala_visualization_2d_svg_escape(&package.axis_config_table.y_label)
    ));

    for series in &package.chart_object.series {
        let style =
            hala_visualization_2d_find_style_entry_typed(&package.style_archive, &series.series_id);
        let color_hex = style
            .filter(|entry| !entry.color_hex.trim().is_empty())
            .map(|entry| entry.color_hex.as_str())
            .unwrap_or("#004E89");
        let line_style_name = style
            .map(|entry| hala_visualization_2d_line_style_name(entry.line_style))
            .unwrap_or("solid");
        let dasharray = style
            .map(|entry| {
                hala_visualization_2d_svg_dasharray(hala_visualization_2d_line_style_name(
                    entry.line_style,
                ))
            })
            .unwrap_or("");
        let line_width = style
            .map(|entry| entry.line_width)
            .filter(|value| *value > 0.0)
            .unwrap_or(2.0);
        let marker_size = style
            .map(|entry| entry.marker_size)
            .filter(|value| *value > 0.0)
            .unwrap_or(4.0);
        let alpha = style.map(|entry| entry.alpha).unwrap_or(1.0);
        let points = series
            .x_values
            .iter()
            .copied()
            .zip(series.y_values.iter().copied())
            .filter_map(|(x_value, y_value)| {
                hala_visualization_2d_project_svg_point(
                    x_value,
                    y_value,
                    x_scale,
                    y_scale,
                    x_limits,
                    y_limits,
                    plot_left,
                    plot_top,
                    plot_width,
                    plot_height,
                )
            })
            .map(|(x_screen, y_screen)| format!("{x_screen:.2},{y_screen:.2}"))
            .collect::<Vec<_>>();

        if points.is_empty() {
            continue;
        }

        if matches!(
            package.chart_object.plot_kind,
            Visualization2DPlotKind::Bar | Visualization2DPlotKind::Histogram
        ) {
            let baseline_y =
                hala_visualization_2d_svg_baseline_y(y_limits, y_scale, plot_top, plot_height);
            let bar_width = plot_width / ((series.point_count.max(1) as f64) * 1.8);
            for (x_value, y_value) in series
                .x_values
                .iter()
                .copied()
                .zip(series.y_values.iter().copied())
            {
                let Some((screen_x, screen_y)) = hala_visualization_2d_project_svg_point(
                    x_value,
                    y_value,
                    x_scale,
                    y_scale,
                    x_limits,
                    y_limits,
                    plot_left,
                    plot_top,
                    plot_width,
                    plot_height,
                ) else {
                    continue;
                };
                svg.push(format!(
                    "<rect x=\"{:.2}\" y=\"{:.2}\" width=\"{:.2}\" height=\"{:.2}\" fill=\"{}\" opacity=\"{alpha:.2}\"/>",
                    screen_x - (bar_width / 2.0),
                    screen_y.min(baseline_y),
                    bar_width.max(3.0),
                    (baseline_y - screen_y).abs().max(1.0),
                    hala_visualization_2d_svg_escape(color_hex),
                ));
            }
        } else if matches!(
            package.chart_object.plot_kind,
            Visualization2DPlotKind::Line | Visualization2DPlotKind::Scatter
        ) {
            let is_stem = matches!(
                package.chart_object.plot_kind,
                Visualization2DPlotKind::Line
            ) && line_style_name == "stem";

            if is_stem {
                let baseline_y =
                    hala_visualization_2d_svg_baseline_y(y_limits, y_scale, plot_top, plot_height);
                for (x_value, y_value) in series
                    .x_values
                    .iter()
                    .copied()
                    .zip(series.y_values.iter().copied())
                {
                    let Some((screen_x, screen_y)) = hala_visualization_2d_project_svg_point(
                        x_value,
                        y_value,
                        x_scale,
                        y_scale,
                        x_limits,
                        y_limits,
                        plot_left,
                        plot_top,
                        plot_width,
                        plot_height,
                    ) else {
                        continue;
                    };
                    svg.push(format!(
                        "<line x1=\"{screen_x:.2}\" y1=\"{baseline_y:.2}\" x2=\"{screen_x:.2}\" y2=\"{screen_y:.2}\" stroke=\"{}\" stroke-width=\"{line_width:.2}\" opacity=\"{alpha:.2}\"/>",
                        hala_visualization_2d_svg_escape(color_hex),
                    ));
                }
            } else if matches!(
                package.chart_object.plot_kind,
                Visualization2DPlotKind::Line
            ) {
                let mut polyline = format!(
                    "<polyline fill=\"none\" stroke=\"{}\" stroke-width=\"{line_width:.2}\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"{alpha:.2}\"",
                    hala_visualization_2d_svg_escape(color_hex),
                );
                if !dasharray.is_empty() {
                    let _ = write!(
                        &mut polyline,
                        " stroke-dasharray=\"{}\"",
                        hala_visualization_2d_svg_escape(dasharray)
                    );
                }
                let _ = write!(&mut polyline, " points=\"{}\"/>", points.join(" "));
                svg.push(polyline);
            }

            for (x_value, y_value) in series
                .x_values
                .iter()
                .copied()
                .zip(series.y_values.iter().copied())
            {
                let Some((screen_x, screen_y)) = hala_visualization_2d_project_svg_point(
                    x_value,
                    y_value,
                    x_scale,
                    y_scale,
                    x_limits,
                    y_limits,
                    plot_left,
                    plot_top,
                    plot_width,
                    plot_height,
                ) else {
                    continue;
                };
                svg.push(format!(
                    "<circle cx=\"{screen_x:.2}\" cy=\"{screen_y:.2}\" r=\"{:.2}\" fill=\"{}\" opacity=\"{alpha:.2}\"/>",
                    (marker_size * 0.45).max(1.4),
                    hala_visualization_2d_svg_escape(color_hex),
                ));
            }
        } else {
            let mut polyline = format!(
                "<polyline fill=\"none\" stroke=\"{}\" stroke-width=\"{line_width:.2}\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"{alpha:.2}\"",
                hala_visualization_2d_svg_escape(color_hex),
            );
            if !dasharray.is_empty() {
                let _ = write!(
                    &mut polyline,
                    " stroke-dasharray=\"{}\"",
                    hala_visualization_2d_svg_escape(dasharray)
                );
            }
            let _ = write!(&mut polyline, " points=\"{}\"/>", points.join(" "));
            svg.push(polyline);
        }
    }

    svg.push(format!(
        "<text x=\"{:.2}\" y=\"92.00\" font-size=\"12\" fill=\"#433b31\">{}</text>",
        info_left + 18.0,
        hala_visualization_2d_svg_escape(&package.description_card.summary)
    ));
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"114.00\" font-size=\"12\" fill=\"#433b31\">{}</text>",
        info_left + 18.0,
        hala_visualization_2d_svg_escape(&package.description_card.interpretation)
    ));
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"136.00\" font-size=\"12\" fill=\"#433b31\">Scenario: {}</text>",
        info_left + 18.0,
        hala_visualization_2d_svg_escape(&package.description_card.scenario)
    ));
    svg.push(format!(
        "<text x=\"{:.2}\" y=\"158.00\" font-size=\"12\" fill=\"#433b31\">Workspace: {}</text>",
        info_left + 18.0,
        hala_visualization_2d_svg_escape(&package.workspace_targets.join(", "))
    ));

    if package.axis_config_table.legend_enabled {
        for (index, series) in package.chart_object.series.iter().enumerate() {
            let y_line = 214.0 + (index as f64 * 24.0);
            let color_hex = hala_visualization_2d_find_style_entry_typed(
                &package.style_archive,
                &series.series_id,
            )
            .filter(|entry| !entry.color_hex.trim().is_empty())
            .map(|entry| entry.color_hex.as_str())
            .unwrap_or("#004E89");
            svg.push(format!(
                "<line x1=\"{:.2}\" y1=\"{y_line:.2}\" x2=\"{:.2}\" y2=\"{y_line:.2}\" stroke=\"{}\" stroke-width=\"3\"/>",
                info_left + 18.0,
                info_left + 46.0,
                hala_visualization_2d_svg_escape(color_hex),
            ));
            svg.push(format!(
                "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"12\" fill=\"#433b31\">{}</text>",
                info_left + 56.0,
                y_line + 4.0,
                hala_visualization_2d_svg_escape(&series.label)
            ));
        }
    }

    svg.push(format!(
        "<text x=\"{:.2}\" y=\"{evidence_top:.2}\" font-size=\"12\" font-weight=\"700\" fill=\"#2f2922\">Evidence Assets</text>",
        info_left + 18.0
    ));
    for (index, asset) in package.description_card.evidence_assets.iter().enumerate() {
        svg.push(format!(
            "<text x=\"{:.2}\" y=\"{:.2}\" font-size=\"11\" fill=\"#665d50\">{}</text>",
            info_left + 18.0,
            evidence_top + 20.0 + (index as f64 * 18.0),
            hala_visualization_2d_svg_escape(asset)
        ));
    }

    svg.push("</svg>".to_string());
    svg.join("\n")
}

fn hala_visualization_2d_gallery_entry_json(package: &VisualizationSamplePackage) -> String {
    format!(
        concat!(
            "{{",
            "\"object_type\": \"hala.visualization_2d_gallery_entry\", ",
            "\"version_tag\": \"{}\", ",
            "\"package_id\": \"{}\", ",
            "\"scenario\": \"{}\", ",
            "\"title\": \"{}\", ",
            "\"preview_asset\": \"visual_regression_gallery/plot_preview.svg\", ",
            "\"template_validation_asset\": \"validation/template_validation_report.json\", ",
            "\"workspace_targets\": {}, ",
            "\"evidence_assets\": {}, ",
            "\"acceptance_report_asset\": \"visual_regression_gallery/acceptance_report.json\"",
            "}}"
        ),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
        hala_visualization_2d_json_escape(package.package_id),
        hala_visualization_2d_json_escape(package.scenario),
        hala_visualization_2d_json_escape(package.title),
        hala_visualization_2d_json_string_array(&[
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        ]),
        hala_visualization_2d_json_string_array(package.evidence_assets),
    )
}

fn hala_visualization_2d_sample_manifest_json(sample: &Visualization2DAcceptanceSample) -> String {
    format!(
        concat!(
            "{{",
            "\"object_type\": \"hala.visualization_2d_sample_manifest\", ",
            "\"version_tag\": \"{}\", ",
            "\"sample\": {}, ",
            "\"package_asset\": \"visualization_result_object_pack/plot_result_package.json\", ",
            "\"scene_cache_asset\": \"render_scene_cache_pack/plot_scene_cache.json\", ",
            "\"workflow_bundle_asset\": \"visualization_result_object_pack/workflow_bundle.json\", ",
            "\"regression_sample_pack_asset\": \"visual_regression_gallery/regression_sample_pack.json\", ",
            "\"acceptance_report_asset\": \"visual_regression_gallery/acceptance_report.json\", ",
            "\"template_validation_report_asset\": \"validation/template_validation_report.json\", ",
            "\"preview_asset\": \"visual_regression_gallery/plot_preview.svg\", ",
            "\"governance_assets\": {{",
            "\"acceptance_gates\": \"visualization_2d_acceptance_gates\", ",
            "\"acceptance_samples\": \"visualization_2d_acceptance_samples\", ",
            "\"capability_commitments\": \"visualization_2d_capability_commitments\", ",
            "\"backflow_contract\": \"visualization_2d_backflow_contract\", ",
            "\"relationship_contracts\": \"visualization_2d_relationship_contracts\", ",
            "\"diagnostic_contracts\": \"visualization_2d_diagnostic_contracts\", ",
            "\"performance_baseline\": \"visualization_2d_performance_baseline\", ",
            "\"foundation_manifest\": \"visualization_2d_foundation_freeze_manifest\"",
            "}}",
            "}}"
        ),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
        hala_visualization_2d_acceptance_sample_json(sample),
    )
}

fn hala_visualization_2d_archive_manifest_json(sample_id: &str) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"schema_version\": 1,\n",
            "  \"archive_assets\": {{\n",
            "    \"chart_object\": \"visualization_result_object_pack/chart_object.json\",\n",
            "    \"result_description_card\": \"visualization_result_object_pack/result_description_card.json\",\n",
            "    \"plot_result_package\": \"visualization_result_object_pack/plot_result_package.json\",\n",
            "    \"workflow_bundle\": \"visualization_result_object_pack/workflow_bundle.json\",\n",
            "    \"axis_config_table\": \"render_scene_cache_pack/axis_config_table.json\",\n",
            "    \"series_style_archive\": \"render_scene_cache_pack/series_style_archive.json\",\n",
            "    \"plot_scene_cache\": \"render_scene_cache_pack/plot_scene_cache.json\",\n",
            "    \"acceptance_report\": \"visual_regression_gallery/acceptance_report.json\",\n",
            "    \"template_validation_report\": \"validation/template_validation_report.json\",\n",
            "    \"gallery_entry\": \"visual_regression_gallery/gallery_entry.json\",\n",
            "    \"sample_manifest\": \"visual_regression_gallery/sample_manifest.json\",\n",
            "    \"regression_sample_pack\": \"visual_regression_gallery/regression_sample_pack.json\",\n",
            "    \"plot_preview\": \"visual_regression_gallery/plot_preview.svg\"\n",
            "  }},\n",
            "  \"governance_assets\": {{\n",
            "    \"acceptance_gates\": \"visualization_2d_acceptance_gates\",\n",
            "    \"acceptance_samples\": \"visualization_2d_acceptance_samples\",\n",
            "    \"capability_commitments\": \"visualization_2d_capability_commitments\",\n",
            "    \"backflow_contract\": \"visualization_2d_backflow_contract\",\n",
            "    \"relationship_contracts\": \"visualization_2d_relationship_contracts\",\n",
            "    \"diagnostic_contracts\": \"visualization_2d_diagnostic_contracts\",\n",
            "    \"performance_baseline\": \"visualization_2d_performance_baseline\",\n",
            "    \"foundation_manifest\": \"visualization_2d_foundation_freeze_manifest\"\n",
            "  }}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(sample_id),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
    )
}

fn hala_visualization_2d_archive_relative_path(root: &Path, path: &Path) -> io::Result<String> {
    let relative = path.strip_prefix(root).map_err(|_| {
        io::Error::new(
            io::ErrorKind::InvalidInput,
            "visualization archive output escaped the requested root",
        )
    })?;
    Ok(relative.to_string_lossy().replace('\\', "/"))
}

fn hala_visualization_2d_json_string_entries(
    values: &BTreeMap<String, String>,
    indent: &str,
) -> String {
    values
        .iter()
        .map(|(key, value)| {
            format!(
                "{indent}\"{}\": \"{}\"",
                hala_visualization_2d_json_escape(key),
                hala_visualization_2d_json_escape(value),
            )
        })
        .collect::<Vec<_>>()
        .join(",\n")
}

fn hala_visualization_2d_foundation_archive_metadata_payloads(
) -> io::Result<Vec<(&'static str, String, &'static str)>> {
    let packet = visualization_2d_foundation_packet();
    Ok(vec![
        (
            "asset_manifest.json",
            format!(
                concat!("{{\n", "  \"assets\": {}\n", "}}"),
                hala_visualization_2d_asset_manifest_json(),
            ),
            "asset_manifest",
        ),
        (
            "foundation_packet.json",
            hala_visualization_2d_foundation_packet_json()?,
            "foundation_packet",
        ),
        (
            "foundation_readiness.json",
            hala_visualization_2d_foundation_readiness_json(),
            "foundation_readiness",
        ),
        (
            "phase_progression.json",
            hala_visualization_2d_phase_progression_json(),
            "phase_progression",
        ),
        (
            "first_usable_readiness_report.json",
            hala_visualization_2d_first_usable_readiness_report_json(),
            "first_usable_readiness_report",
        ),
        (
            "foundation_asset_validation_summary.json",
            hala_visualization_2d_foundation_asset_validation_summary_json(
                &hala_visualization_2d_foundation_asset_validation_summary(),
            ),
            "foundation_asset_validation_summary",
        ),
        (
            "frozen_asset_alignment_report.json",
            hala_visualization_2d_frozen_asset_alignment_report_json(
                &hala_visualization_2d_frozen_asset_alignment_report(),
            ),
            "frozen_asset_alignment_report",
        ),
        (
            "foundation_manifest.json",
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON.to_string(),
            "foundation_manifest",
        ),
        (
            "formal_objects.json",
            format!(
                concat!("{{\n", "  \"formal_objects\": {}\n", "}}"),
                hala_visualization_2d_formal_objects_json(&hala_visualization_2d_formal_objects()?),
            ),
            "formal_objects",
        ),
        (
            "stage_deliverables.json",
            format!(
                concat!("{{\n", "  \"stage_deliverables\": {}\n", "}}"),
                hala_visualization_2d_stage_deliverables_json(packet.stage_deliverables),
            ),
            "stage_deliverables",
        ),
        (
            "template_assets.json",
            format!(
                concat!("{{\n", "  \"template_assets\": {}\n", "}}"),
                hala_visualization_2d_template_assets_json(packet.template_assets),
            ),
            "template_assets",
        ),
    ])
}

fn hala_visualization_2d_foundation_archive_manifest_json(
    written: &BTreeMap<String, String>,
    root: &Path,
) -> io::Result<String> {
    let mut governance_assets = BTreeMap::new();
    let mut metadata_assets = BTreeMap::new();

    for (key, path) in written {
        let relative_path = hala_visualization_2d_archive_relative_path(root, Path::new(path))?;
        if let Some(asset_name) = key.strip_prefix("asset:") {
            governance_assets.insert(asset_name.to_string(), relative_path);
        } else {
            metadata_assets.insert(key.clone(), relative_path);
        }
    }

    Ok(format!(
        concat!(
            "{{\n",
            "  \"object_type\": \"hala.visualization_2d_foundation_archive_manifest\",\n",
            "  \"packet\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"schema_version\": 1,\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"archive_manifest_asset\": \"archive_manifest.json\",\n",
            "  \"asset_root\": \"assets\",\n",
            "  \"governance_assets\": {{\n",
            "{}\n",
            "  }},\n",
            "  \"metadata_assets\": {{\n",
            "{}\n",
            "  }},\n",
            "  \"archive_entry_count\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_FOUNDATION_PACKET),
        hala_visualization_2d_json_escape(hala_visualization_2d_stage_name(
            Visualization2DStage::FoundationFrozen,
        )),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
        hala_visualization_2d_json_string_entries(&governance_assets, "    "),
        hala_visualization_2d_json_string_entries(&metadata_assets, "    "),
        governance_assets.len() + metadata_assets.len(),
    ))
}

pub fn hala_visualization_2d_foundation_packet_json() -> io::Result<String> {
    let packet = visualization_2d_foundation_packet();
    let formal_objects = hala_visualization_2d_formal_objects()?;

    Ok(format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_capabilities\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"formal_asset_packs\": {},\n",
            "  \"workflows\": {},\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_samples\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"bridge_plan\": {},\n",
            "  \"asset_paths\": {},\n",
            "  \"runtime_alignment\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"reference_profiles\": {},\n",
            "  \"hardware_evaluation_lanes\": {},\n",
            "  \"foundation_backflow_targets\": {},\n",
            "  \"workspace_entry_id\": \"{}\",\n",
            "  \"public_sample_ids\": {},\n",
            "  \"stage_exit_criteria\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(packet.packet),
        hala_visualization_2d_json_escape(packet.version_tag),
        hala_visualization_2d_json_escape(hala_visualization_2d_stage_name(packet.stage)),
        hala_visualization_2d_json_string_array(packet.public_capabilities),
        hala_visualization_2d_json_string_array(packet.internal_validation_capabilities),
        hala_visualization_2d_formal_objects_json(&formal_objects),
        hala_visualization_2d_formal_asset_packs_json(packet.formal_asset_packs),
        hala_visualization_2d_workflow_contracts_json(packet.workflows),
        VISUALIZATION_2D_ACCEPTANCE_GATES_JSON,
        VISUALIZATION_2D_ACCEPTANCE_SAMPLES_JSON,
        hala_visualization_2d_template_assets_json(packet.template_assets),
        hala_visualization_2d_stage_deliverables_json(packet.stage_deliverables),
        hala_visualization_2d_external_bridges_json(packet.external_bridges),
        hala_visualization_2d_bridge_plan_json(&packet.bridge_plan),
        hala_visualization_2d_json_string_array(packet.asset_paths),
        hala_visualization_2d_json_string_array(packet.runtime_alignment),
        hala_visualization_2d_shared_foundation_alignment_json(packet.shared_foundation_alignment),
        hala_visualization_2d_json_string_array(packet.integration_targets),
        hala_visualization_2d_json_string_array(packet.reference_profiles),
        hala_visualization_2d_json_string_array(packet.hardware_evaluation_lanes),
        hala_visualization_2d_json_string_array(packet.foundation_backflow_targets),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID),
        hala_visualization_2d_json_string_array(&HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS),
        hala_visualization_2d_json_string_array(&HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA),
    ))
}

pub fn hala_visualization_2d_foundation_readiness() -> VisualizationFoundationReadiness {
    let readiness = typed_visualization_2d_foundation_readiness();
    let gate_statuses = readiness
        .gate_statuses
        .iter()
        .map(|(name, passed)| ((*name).to_string(), *passed))
        .collect::<BTreeMap<_, _>>();
    let blocking_items = readiness
        .blocking_items
        .iter()
        .map(|name| (*name).to_string())
        .collect::<Vec<_>>();

    VisualizationFoundationReadiness {
        packet: readiness.packet,
        current_stage: hala_visualization_2d_stage_name(readiness.current_stage),
        promotion_target: hala_visualization_2d_stage_name(readiness.promotion_target),
        public_capability_count: readiness.public_capability_count,
        internal_validation_capability_count: readiness.internal_validation_capability_count,
        formal_object_count: readiness.formal_object_count,
        workflow_count: readiness.workflow_count,
        stage_deliverable_count: readiness.stage_deliverable_count,
        acceptance_sample_count: readiness.acceptance_sample_count,
        public_sample_count: readiness.public_sample_count,
        whole_machine_route_count: readiness.whole_machine_route_count,
        foundation_backflow_target_count: readiness.foundation_backflow_target_count,
        shared_reuse_point_count: readiness.shared_reuse_point_count,
        public_capability_coverage_ratio: readiness.public_capability_coverage_ratio,
        internal_validation_coverage_ratio: readiness.internal_validation_coverage_ratio,
        formal_object_coverage_ratio: readiness.formal_object_coverage_ratio,
        workflow_coverage_ratio: readiness.workflow_coverage_ratio,
        stage_deliverable_coverage_ratio: readiness.stage_deliverable_coverage_ratio,
        acceptance_sample_coverage_ratio: readiness.acceptance_sample_coverage_ratio,
        public_sample_coverage_ratio: readiness.public_sample_coverage_ratio,
        whole_machine_route_coverage_ratio: readiness.whole_machine_route_coverage_ratio,
        foundation_backflow_target_coverage_ratio: readiness
            .foundation_backflow_target_coverage_ratio,
        shared_reuse_point_coverage_ratio: readiness.shared_reuse_point_coverage_ratio,
        bridge_exit_coverage_ratio: readiness.bridge_exit_coverage_ratio,
        shared_foundation_alignment_ratio: readiness.shared_foundation_alignment_ratio,
        reference_profile_coverage_ratio: readiness.reference_profile_coverage_ratio,
        public_acceptance_pass_ratio: readiness.public_acceptance_pass_ratio,
        acceptance_pass_ratio: readiness.acceptance_pass_ratio,
        gate_statuses,
        blocking_items,
        promotion_ready: readiness.promotion_ready,
    }
}

pub fn hala_visualization_2d_phase_progression() -> Vec<VisualizationPhaseProgressionStep> {
    typed_visualization_2d_phase_progression()
        .iter()
        .map(|step| VisualizationPhaseProgressionStep {
            stage: hala_visualization_2d_stage_name(step.stage).to_string(),
            focus: step.focus.to_string(),
        })
        .collect()
}

pub fn hala_visualization_2d_first_usable_readiness_report(
) -> VisualizationFirstUsableReadinessReport {
    let report = typed_visualization_2d_first_usable_readiness_report();

    VisualizationFirstUsableReadinessReport {
        packet: report.packet.to_string(),
        current_stage: hala_visualization_2d_stage_name(report.current_stage).to_string(),
        target_stage: hala_visualization_2d_stage_name(report.target_stage).to_string(),
        target_stage_focus: report.target_stage_focus.to_string(),
        status: report.status.to_string(),
        foundation_ready: report.foundation_ready,
        acceptance_all_passed: report.acceptance_all_passed,
        public_capability_count: report.public_capability_count,
        internal_validation_capability_count: report.internal_validation_capability_count,
        deliverable_count: report.deliverable_count,
        external_bridge_count: report.external_bridge_count,
        whole_machine_route_count: report.whole_machine_route_count,
        integration_target_count: report.integration_target_count,
        reference_profile_count: report.reference_profile_count,
        hardware_evaluation_lane_count: report.hardware_evaluation_lane_count,
        pending_promotion_capability_ids: report
            .pending_promotion_capability_ids
            .iter()
            .map(|item| (*item).to_string())
            .collect(),
        blocking_bridge_ids: report
            .blocking_bridge_ids
            .iter()
            .map(|item| (*item).to_string())
            .collect(),
        missing_delivery_categories: report
            .missing_delivery_categories
            .iter()
            .map(|item| (*item).to_string())
            .collect(),
        blocking_reasons: report
            .blocking_reasons
            .iter()
            .map(|item| (*item).to_string())
            .collect(),
    }
}

pub fn hala_visualization_2d_foundation_readiness_json() -> String {
    let readiness = hala_visualization_2d_foundation_readiness();
    format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"current_stage\": \"{}\",\n",
            "  \"promotion_target\": \"{}\",\n",
            "  \"public_capability_count\": {},\n",
            "  \"internal_validation_capability_count\": {},\n",
            "  \"formal_object_count\": {},\n",
            "  \"workflow_count\": {},\n",
            "  \"stage_deliverable_count\": {},\n",
            "  \"acceptance_sample_count\": {},\n",
            "  \"public_sample_count\": {},\n",
            "  \"whole_machine_route_count\": {},\n",
            "  \"foundation_backflow_target_count\": {},\n",
            "  \"shared_reuse_point_count\": {},\n",
            "  \"public_capability_coverage_ratio\": {:.6},\n",
            "  \"internal_validation_coverage_ratio\": {:.6},\n",
            "  \"formal_object_coverage_ratio\": {:.6},\n",
            "  \"workflow_coverage_ratio\": {:.6},\n",
            "  \"stage_deliverable_coverage_ratio\": {:.6},\n",
            "  \"acceptance_sample_coverage_ratio\": {:.6},\n",
            "  \"public_sample_coverage_ratio\": {:.6},\n",
            "  \"whole_machine_route_coverage_ratio\": {:.6},\n",
            "  \"foundation_backflow_target_coverage_ratio\": {:.6},\n",
            "  \"shared_reuse_point_coverage_ratio\": {:.6},\n",
            "  \"bridge_exit_coverage_ratio\": {:.6},\n",
            "  \"shared_foundation_alignment_ratio\": {:.6},\n",
            "  \"reference_profile_coverage_ratio\": {:.6},\n",
            "  \"public_acceptance_pass_ratio\": {:.6},\n",
            "  \"acceptance_pass_ratio\": {:.6},\n",
            "  \"gate_statuses\": {},\n",
            "  \"blocking_items\": {},\n",
            "  \"promotion_ready\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(readiness.packet),
        hala_visualization_2d_json_escape(readiness.current_stage),
        hala_visualization_2d_json_escape(readiness.promotion_target),
        readiness.public_capability_count,
        readiness.internal_validation_capability_count,
        readiness.formal_object_count,
        readiness.workflow_count,
        readiness.stage_deliverable_count,
        readiness.acceptance_sample_count,
        readiness.public_sample_count,
        readiness.whole_machine_route_count,
        readiness.foundation_backflow_target_count,
        readiness.shared_reuse_point_count,
        readiness.public_capability_coverage_ratio,
        readiness.internal_validation_coverage_ratio,
        readiness.formal_object_coverage_ratio,
        readiness.workflow_coverage_ratio,
        readiness.stage_deliverable_coverage_ratio,
        readiness.acceptance_sample_coverage_ratio,
        readiness.public_sample_coverage_ratio,
        readiness.whole_machine_route_coverage_ratio,
        readiness.foundation_backflow_target_coverage_ratio,
        readiness.shared_reuse_point_coverage_ratio,
        readiness.bridge_exit_coverage_ratio,
        readiness.shared_foundation_alignment_ratio,
        readiness.reference_profile_coverage_ratio,
        readiness.public_acceptance_pass_ratio,
        readiness.acceptance_pass_ratio,
        hala_visualization_2d_json_bool_map(&readiness.gate_statuses),
        hala_visualization_2d_json_string_array(&readiness.blocking_items),
        hala_visualization_2d_bool_name(readiness.promotion_ready),
    )
}

pub fn hala_visualization_2d_phase_progression_json() -> String {
    let steps = hala_visualization_2d_phase_progression();
    let mut json = String::from("[\n");

    for (index, step) in steps.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"stage\": \"{}\",\n    \"focus\": \"{}\"\n  }}",
            hala_visualization_2d_json_escape(&step.stage),
            hala_visualization_2d_json_escape(&step.focus),
        );
    }

    json.push_str("\n]");
    json
}

pub fn hala_visualization_2d_first_usable_readiness_report_json() -> String {
    let report = hala_visualization_2d_first_usable_readiness_report();

    format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"current_stage\": \"{}\",\n",
            "  \"target_stage\": \"{}\",\n",
            "  \"target_stage_focus\": \"{}\",\n",
            "  \"status\": \"{}\",\n",
            "  \"foundation_ready\": {},\n",
            "  \"acceptance_all_passed\": {},\n",
            "  \"public_capability_count\": {},\n",
            "  \"internal_validation_capability_count\": {},\n",
            "  \"deliverable_count\": {},\n",
            "  \"external_bridge_count\": {},\n",
            "  \"whole_machine_route_count\": {},\n",
            "  \"integration_target_count\": {},\n",
            "  \"reference_profile_count\": {},\n",
            "  \"hardware_evaluation_lane_count\": {},\n",
            "  \"pending_promotion_capability_ids\": {},\n",
            "  \"blocking_bridge_ids\": {},\n",
            "  \"missing_delivery_categories\": {},\n",
            "  \"blocking_reasons\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(&report.packet),
        hala_visualization_2d_json_escape(&report.current_stage),
        hala_visualization_2d_json_escape(&report.target_stage),
        hala_visualization_2d_json_escape(&report.target_stage_focus),
        hala_visualization_2d_json_escape(&report.status),
        hala_visualization_2d_bool_name(report.foundation_ready),
        hala_visualization_2d_bool_name(report.acceptance_all_passed),
        report.public_capability_count,
        report.internal_validation_capability_count,
        report.deliverable_count,
        report.external_bridge_count,
        report.whole_machine_route_count,
        report.integration_target_count,
        report.reference_profile_count,
        report.hardware_evaluation_lane_count,
        hala_visualization_2d_json_string_array(&report.pending_promotion_capability_ids),
        hala_visualization_2d_json_string_array(&report.blocking_bridge_ids),
        hala_visualization_2d_json_string_array(&report.missing_delivery_categories),
        hala_visualization_2d_json_string_array(&report.blocking_reasons),
    )
}

fn hala_visualization_2d_whole_machine_commitment_json() -> String {
    let commitment = typed_visualization_2d_whole_machine_commitment();
    format!(
        concat!(
            "{{",
            "\"entry_id\": \"{}\", ",
            "\"current_commitment\": \"public_mainline\", ",
            "\"delivery_stage\": \"foundation_frozen\", ",
            "\"integration_targets\": {}, ",
            "\"evidence_assets\": {}",
            "}}"
        ),
        hala_visualization_2d_json_escape(commitment.entry_id),
        hala_visualization_2d_json_string_array(commitment.integration_targets),
        hala_visualization_2d_json_string_array(commitment.evidence_assets),
    )
}

fn hala_visualization_2d_whole_machine_routes_json() -> String {
    let routes = typed_visualization_2d_whole_machine_routes();
    let mut json = String::from("[");

    for (index, route) in routes.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let preview_asset = route
            .default_preview_asset
            .map(|asset| format!("\"{}\"", hala_visualization_2d_json_escape(asset)))
            .unwrap_or_else(|| "null".to_string());
        let _ = write!(
            &mut json,
            concat!(
                "\n  {{",
                "\"entry_id\": \"{}\", ",
                "\"accepted_record_kinds\": {}, ",
                "\"required_assets\": {}, ",
                "\"required_contract_assets\": {}, ",
                "\"default_preview_asset\": {}, ",
                "\"required_diagnostic_tags\": {}",
                "}}"
            ),
            hala_visualization_2d_json_escape(route.entry_id),
            hala_visualization_2d_json_string_array(route.accepted_record_kinds),
            hala_visualization_2d_json_string_array(route.required_assets),
            hala_visualization_2d_json_string_array(route.required_contract_assets),
            preview_asset,
            hala_visualization_2d_json_string_array(route.required_diagnostic_tags),
        );
    }
    if !routes.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_workspace_entry_json(
    public_only: bool,
    workflow_names: &[String],
) -> String {
    let workspace_entry = typed_visualization_2d_workspace_entry(public_only);
    let preview_surface = typed_visualization_2d_preview_surface_contract();
    let whole_machine_commitment_json = hala_visualization_2d_whole_machine_commitment_json();
    let whole_machine_routes_json = hala_visualization_2d_whole_machine_routes_json();
    let governance_assets = workspace_entry
        .governance_assets
        .iter()
        .map(|(key, value)| {
            format!(
                "    \"{}\": \"{}\"",
                hala_visualization_2d_json_escape(key),
                hala_visualization_2d_json_escape(value),
            )
        })
        .collect::<Vec<_>>()
        .join(",\n");
    let diagnostics_json = format!(
        concat!(
            "[{{",
            "\"code\": \"HALA_VIS2D_WORKSPACE_ENTRY_READY\", ",
            "\"severity\": \"info\", ",
            "\"message\": \"the frozen 2d scientific visualization workspace entry is ready for desktop shell, task scheduler, and project space routing\", ",
            "\"context\": {{\"entry_id\": \"{}\", \"workflow_bundle_count\": {}, \"sample_pack_count\": {}, \"public_only\": {}}}",
            "}}]"
        ),
        hala_visualization_2d_json_escape(workspace_entry.entry_id),
        workflow_names.len(),
        workflow_names.len(),
        hala_visualization_2d_bool_name(public_only),
    );

    format!(
        concat!(
            "{{\n",
            "  \"object_type\": \"hala.visualization_2d_workspace_entry\",\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"entry_id\": \"{}\",\n",
            "  \"current_commitment\": \"public_mainline\",\n",
            "  \"delivery_stage\": \"foundation_frozen\",\n",
            "  \"integration_targets\": {},\n",
            "  \"workflow_bundle_assets\": {},\n",
            "  \"sample_pack_assets\": {},\n",
            "  \"public_sample_ids\": {},\n",
            "  \"governance_assets\": {{\n",
            "{}\n",
            "  }},\n",
            "  \"asset_manifest_asset\": \"{}\",\n",
            "  \"workspace_record_asset\": \"{}\",\n",
            "  \"foundation_packet_asset\": \"{}\",\n",
            "  \"foundation_manifest_asset\": \"{}\",\n",
            "  \"workspace_template_asset\": \"{}\",\n",
            "  \"preview_surface\": {{\n",
            "    \"surface_id\": \"{}\",\n",
            "    \"asset_path\": \"{}\",\n",
            "    \"bridge_exit_conditions\": {},\n",
            "    \"required_contract_assets\": {}\n",
            "  }},\n",
            "  \"whole_machine_commitment\": {},\n",
            "  \"whole_machine_routes\": {},\n",
            "  \"diagnostics\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG),
        hala_visualization_2d_json_escape(workspace_entry.entry_id),
        hala_visualization_2d_json_string_array(workspace_entry.integration_targets),
        hala_visualization_2d_json_string_array(&workspace_entry.workflow_bundle_assets),
        hala_visualization_2d_json_string_array(&workspace_entry.sample_pack_assets),
        hala_visualization_2d_json_string_array(workspace_entry.public_sample_ids),
        governance_assets,
        hala_visualization_2d_json_escape(workspace_entry.asset_manifest_asset),
        hala_visualization_2d_json_escape(workspace_entry.workspace_record_asset),
        hala_visualization_2d_json_escape(workspace_entry.foundation_packet_asset),
        hala_visualization_2d_json_escape(workspace_entry.foundation_manifest_asset),
        hala_visualization_2d_json_escape(workspace_entry.workspace_template_asset),
        hala_visualization_2d_json_escape(preview_surface.surface_id),
        hala_visualization_2d_json_escape(preview_surface.asset_path),
        hala_visualization_2d_json_string_array(preview_surface.bridge_exit_conditions),
        hala_visualization_2d_json_string_array(preview_surface.required_contract_assets),
        whole_machine_commitment_json,
        whole_machine_routes_json,
        diagnostics_json,
    )
}

pub fn hala_visualization_2d_regression_sample_pack_json(name: &str) -> io::Result<Option<String>> {
    let packet = visualization_2d_foundation_packet();
    let Some(sample) = packet
        .acceptance_samples
        .iter()
        .find(|sample| sample.sample_id == name)
    else {
        return Ok(None);
    };
    let Some(contract) = packet
        .workflows
        .iter()
        .find(|contract| contract.workflow_id == sample.workflow_id)
    else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization regression sample missing workflow contract",
        ));
    };

    let mut json = String::new();
    let _ = write!(
        &mut json,
        concat!(
            "{{\n",
            "  \"pack_id\": \"vis2d_sample_pack.{}\",\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"scenario\": \"{}\",\n",
            "  \"workflow_id\": \"{}\",\n",
            "  \"reference_profile\": \"{}\",\n",
            "  \"public\": {},\n",
            "  \"workflow_bundle_asset\": \"workflow_bundles/{}.json\",\n",
            "  \"governance_assets\": {{\n",
            "    \"capability_commitments\": \"assets/visualization_2d_capability_commitments.json\",\n",
            "    \"backflow_contract\": \"assets/visualization_2d_backflow_contract.json\",\n",
            "    \"relationship_contracts\": \"assets/visualization_2d_relationship_contracts.json\",\n",
            "    \"diagnostic_contracts\": \"assets/visualization_2d_diagnostic_contracts.json\",\n",
            "    \"performance_baseline\": \"assets/visualization_2d_performance_baseline.json\",\n",
            "    \"foundation_manifest\": \"foundation_manifest.json\"\n",
            "  }},\n",
            "  \"acceptance_sample\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(sample.sample_id),
        hala_visualization_2d_json_escape(sample.sample_id),
        hala_visualization_2d_json_escape(sample.scenario),
        hala_visualization_2d_json_escape(sample.workflow_id),
        hala_visualization_2d_json_escape(contract.reference_profile),
        hala_visualization_2d_bool_name(sample.public_example),
        hala_visualization_2d_json_escape(sample.sample_id),
        hala_visualization_2d_acceptance_sample_json(sample),
    );
    Ok(Some(json))
}

fn hala_visualization_2d_regression_sample_packs_filtered(
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let mut packs = BTreeMap::new();

    for sample_name in hala_visualization_2d_workflow_bundle_names_filtered(public_only) {
        if let Some(pack) = hala_visualization_2d_regression_sample_pack_json(&sample_name)? {
            packs.insert(sample_name, pack);
        }
    }

    Ok(packs)
}

pub fn hala_visualization_2d_regression_sample_packs() -> io::Result<BTreeMap<String, String>> {
    hala_visualization_2d_regression_sample_packs_filtered(false)
}

pub fn hala_visualization_2d_public_regression_sample_packs() -> io::Result<BTreeMap<String, String>>
{
    hala_visualization_2d_regression_sample_packs_filtered(true)
}

fn hala_visualization_2d_workspace_surface_sample_name(workflow_names: &[String]) -> Option<&str> {
    for sample_id in HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS {
        if workflow_names.iter().any(|name| name == sample_id) {
            return Some(sample_id);
        }
    }
    workflow_names.first().map(String::as_str)
}

fn hala_visualization_2d_workspace_records_json(
    workflow_names: &[String],
    surface_sample_name: Option<&str>,
) -> String {
    let preview_surface = typed_visualization_2d_preview_surface_contract();
    let workflow_assets = workflow_names
        .iter()
        .map(|name| {
            format!(
                "{{\"kind\": \"visualization_2d_workflow_bundle\", \"sample_id\": \"{}\", \"asset\": \"workflow_bundles/{}.json\"}}",
                hala_visualization_2d_json_escape(name),
                hala_visualization_2d_json_escape(name),
            )
        })
        .collect::<Vec<_>>();
    let sample_pack_assets = workflow_names
        .iter()
        .map(|name| {
            format!(
                "{{\"kind\": \"visualization_2d_regression_sample_pack\", \"sample_id\": \"{}\", \"asset\": \"sample_packs/{}.json\"}}",
                hala_visualization_2d_json_escape(name),
                hala_visualization_2d_json_escape(name),
            )
        })
        .collect::<Vec<_>>();
    let workspace_surface_records = match surface_sample_name {
        Some(sample_id) => format!(
            concat!(
                "  \"result_object_package\": {{\"kind\": \"visualization_2d_result_object_package\", \"sample_id\": \"{}\", \"asset\": \"visualization_result_object_pack/plot_result_package.json\"}},\n",
                "  \"scene_cache_package\": {{\"kind\": \"visualization_2d_scene_cache_package\", \"sample_id\": \"{}\", \"asset\": \"render_scene_cache_pack/plot_scene_cache.json\"}},\n",
                "  \"acceptance_report\": {{\"kind\": \"visualization_2d_acceptance_report\", \"sample_id\": \"{}\", \"asset\": \"visual_regression_gallery/acceptance_report.json\"}},\n",
                "  \"template_validation_report\": {{\"kind\": \"visualization_2d_template_validation_report\", \"sample_id\": \"{}\", \"asset\": \"validation/template_validation_report.json\"}},\n",
                "  \"gallery_entry\": {{\"kind\": \"visualization_2d_gallery_entry\", \"sample_id\": \"{}\", \"asset\": \"visual_regression_gallery/gallery_entry.json\"}},\n",
                "  \"preview_surface\": {{\"kind\": \"visualization_2d_preview_surface\", \"surface_id\": \"{}\", \"sample_id\": \"{}\", \"asset\": \"{}\"}},\n"
            ),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(preview_surface.surface_id),
            hala_visualization_2d_json_escape(sample_id),
            hala_visualization_2d_json_escape(preview_surface.asset_path),
        ),
        None => String::new(),
    };

    format!(
        concat!(
            "{{\n",
            "  \"workspace_entry\": {{\"kind\": \"visualization_2d_workspace_entry\", \"asset\": \"workspace_entry.json\"}},\n",
            "  \"foundation_packet\": {{\"kind\": \"visualization_2d_foundation_packet\", \"asset\": \"foundation_packet.json\"}},\n",
            "  \"foundation_readiness\": {{\"kind\": \"visualization_2d_foundation_readiness\", \"asset\": \"foundation_readiness.json\"}},\n",
            "  \"phase_progression\": {{\"kind\": \"visualization_2d_phase_progression\", \"asset\": \"phase_progression.json\"}},\n",
            "  \"first_usable_readiness_report\": {{\"kind\": \"visualization_2d_first_usable_readiness_report\", \"asset\": \"first_usable_readiness_report.json\"}},\n",
            "{}",
            "  \"workflow_bundles\": {},\n",
            "  \"sample_packs\": {}\n",
            "}}"
        ),
        workspace_surface_records,
        if workflow_assets.is_empty() {
            "[]".to_string()
        } else {
            format!("[{}]", workflow_assets.join(", "))
        },
        if sample_pack_assets.is_empty() {
            "[]".to_string()
        } else {
            format!("[{}]", sample_pack_assets.join(", "))
        },
    )
}

pub fn hala_visualization_2d_asset_names() -> &'static [&'static str] {
    &[
        "visualization_2d_acceptance_gates",
        "visualization_2d_acceptance_samples",
        "visualization_2d_capability_commitments",
        "visualization_2d_backflow_contract",
        "visualization_2d_relationship_contracts",
        "visualization_2d_diagnostic_contracts",
        "visualization_2d_external_bridge_plan",
        "visualization_2d_performance_baseline",
        "visualization_2d_foundation_freeze_manifest",
        "visualization_2d_workspace_templates",
    ]
}

pub fn hala_visualization_2d_asset(name: &str) -> Option<&'static str> {
    match name {
        "visualization_2d_acceptance_gates" => Some(VISUALIZATION_2D_ACCEPTANCE_GATES_JSON),
        "visualization_2d_acceptance_samples" => Some(VISUALIZATION_2D_ACCEPTANCE_SAMPLES_JSON),
        "visualization_2d_capability_commitments" => {
            Some(VISUALIZATION_2D_CAPABILITY_COMMITMENTS_JSON)
        }
        "visualization_2d_backflow_contract" => Some(VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON),
        "visualization_2d_relationship_contracts" => {
            Some(VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON)
        }
        "visualization_2d_diagnostic_contracts" => Some(VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON),
        "visualization_2d_external_bridge_plan" => Some(VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON),
        "visualization_2d_performance_baseline" => Some(VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON),
        "visualization_2d_foundation_freeze_manifest" => {
            Some(VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON)
        }
        "visualization_2d_workspace_templates" => Some(VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON),
        _ => None,
    }
}

pub fn hala_visualization_2d_asset_path(name: &str) -> io::Result<Option<String>> {
    Ok(hala_visualization_2d_asset_path_internal(name)?.map(|path| path.display().to_string()))
}

pub fn hala_visualization_2d_asset_version(name: &str) -> Option<&'static str> {
    hala_visualization_2d_asset(name).and_then(|text| {
        hala_visualization_2d_json_string_field(text, "version")
            .or_else(|| hala_visualization_2d_json_string_field(text, "version_tag"))
    })
}

pub fn hala_visualization_2d_asset_digest(name: &str) -> Option<String> {
    hala_visualization_2d_asset(name).map(hala_visualization_2d_sha256_hex)
}

pub fn hala_visualization_2d_asset_manifest() -> Vec<VisualizationAssetManifestEntry> {
    hala_visualization_2d_asset_names()
        .iter()
        .filter_map(|name| {
            let asset_path = hala_visualization_2d_asset_path(name)
                .ok()
                .flatten()
                .or_else(|| {
                    hala_visualization_2d_asset_file(name)
                        .map(|file| format!("src/hala/visualization/assets/{file}"))
                })?;
            Some(VisualizationAssetManifestEntry {
                asset_name: *name,
                version: hala_visualization_2d_asset_version(name)?,
                asset_path,
                digest: hala_visualization_2d_asset_digest(name)?,
            })
        })
        .collect()
}

pub fn hala_visualization_2d_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_visualization_2d_asset_names() {
        if let Some(value) = hala_visualization_2d_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

fn hala_visualization_2d_missing_named_assets(
    asset_names: &BTreeSet<String>,
    required_assets: &[String],
) -> Vec<String> {
    required_assets
        .iter()
        .filter(|name| !asset_names.contains(*name))
        .cloned()
        .collect()
}

pub fn hala_visualization_2d_foundation_asset_validation_summary_from_assets<K, V>(
    assets: &BTreeMap<K, V>,
) -> VisualizationFoundationAssetValidationSummary
where
    K: Ord + AsRef<str>,
    V: AsRef<str>,
{
    let asset_map = assets
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();
    let asset_names = asset_map.keys().cloned().collect::<BTreeSet<_>>();
    let manifest_text = asset_map
        .get("visualization_2d_foundation_freeze_manifest")
        .map(String::as_str)
        .unwrap_or("");
    let commitments_text = asset_map
        .get("visualization_2d_capability_commitments")
        .map(String::as_str)
        .unwrap_or("");
    let acceptance_gates_text = asset_map
        .get("visualization_2d_acceptance_gates")
        .map(String::as_str)
        .unwrap_or("");
    let acceptance_samples_text = asset_map
        .get("visualization_2d_acceptance_samples")
        .map(String::as_str)
        .unwrap_or("");
    let backflow_contract_text = asset_map
        .get("visualization_2d_backflow_contract")
        .map(String::as_str)
        .unwrap_or("");
    let external_bridge_plan_text = asset_map
        .get("visualization_2d_external_bridge_plan")
        .map(String::as_str)
        .unwrap_or("");
    let workspace_templates_text = asset_map
        .get("visualization_2d_workspace_templates")
        .map(String::as_str)
        .unwrap_or("");

    let manifest_assets =
        hala_visualization_2d_json_string_array_field_owned(manifest_text, "asset_files")
            .unwrap_or_default();
    let governance_assets =
        hala_visualization_2d_json_map_field(manifest_text, "formal_governance_assets")
            .into_values()
            .collect::<Vec<_>>();
    let supporting_assets = hala_visualization_2d_json_string_array_field_owned(
        backflow_contract_text,
        "supporting_assets",
    )
    .unwrap_or_default();
    let public_capability_ids =
        hala_visualization_2d_object_array(commitments_text, "capability_commitments")
            .into_iter()
            .filter_map(|object_text| {
                let commitment = hala_visualization_2d_json_string_field_owned(
                    object_text,
                    "current_commitment",
                )?;
                if commitment == "public_mainline" {
                    hala_visualization_2d_json_string_field_owned(object_text, "capability_id")
                } else {
                    None
                }
            })
            .collect::<Vec<_>>();
    let internal_validation_capability_ids =
        hala_visualization_2d_object_array(commitments_text, "capability_commitments")
            .into_iter()
            .filter_map(|object_text| {
                let commitment = hala_visualization_2d_json_string_field_owned(
                    object_text,
                    "current_commitment",
                )?;
                if commitment == "internal_validation" {
                    hala_visualization_2d_json_string_field_owned(object_text, "capability_id")
                } else {
                    None
                }
            })
            .collect::<Vec<_>>();
    let public_sample_ids = hala_visualization_2d_object_array(acceptance_samples_text, "samples")
        .into_iter()
        .filter_map(|object_text| {
            if hala_visualization_2d_json_bool_field(object_text, "public_example").unwrap_or(false)
            {
                hala_visualization_2d_json_string_field_owned(object_text, "sample_id")
            } else {
                None
            }
        })
        .collect::<Vec<_>>();
    let internal_validation_sample_ids =
        hala_visualization_2d_object_array(acceptance_samples_text, "samples")
            .into_iter()
            .filter_map(|object_text| {
                let commitment =
                    hala_visualization_2d_json_string_field_owned(object_text, "commitment")?;
                if commitment == "internal_validation" {
                    hala_visualization_2d_json_string_field_owned(object_text, "sample_id")
                } else {
                    None
                }
            })
            .collect::<Vec<_>>();
    let acceptance_gate_dimensions =
        hala_visualization_2d_object_array(acceptance_gates_text, "gates")
            .into_iter()
            .filter_map(|object_text| {
                hala_visualization_2d_json_string_field_owned(object_text, "dimension")
            })
            .collect::<Vec<_>>();
    let deliverable_categories =
        hala_visualization_2d_object_array(manifest_text, "stage_deliverables")
            .into_iter()
            .filter_map(|object_text| {
                hala_visualization_2d_json_string_field_owned(object_text, "category")
            })
            .collect::<BTreeSet<_>>()
            .into_iter()
            .collect::<Vec<_>>();
    let formal_object_ids = hala_visualization_2d_object_array(manifest_text, "formal_objects")
        .into_iter()
        .filter_map(|object_text| {
            hala_visualization_2d_json_string_field_owned(object_text, "object_id")
        })
        .collect::<Vec<_>>();
    let workspace_formal_object_ids =
        hala_visualization_2d_object_array(workspace_templates_text, "formal_object_templates")
            .into_iter()
            .filter_map(|object_text| {
                hala_visualization_2d_json_string_field_owned(object_text, "object_id")
            })
            .collect::<Vec<_>>();
    let whole_machine_entries =
        hala_visualization_2d_object_array(workspace_templates_text, "whole_machine_entries");
    let whole_machine_route_ids = whole_machine_entries
        .iter()
        .filter_map(|object_text| {
            hala_visualization_2d_json_string_field_owned(object_text, "entry_id")
        })
        .collect::<Vec<_>>();
    let whole_machine_entry_id =
        hala_visualization_2d_extract_named_object(commitments_text, "whole_machine_entry")
            .and_then(|object_text| {
                hala_visualization_2d_json_string_field_owned(object_text, "entry_id")
            })
            .unwrap_or_default();
    let workspace_entry_id = hala_visualization_2d_json_string_field_owned(
        workspace_templates_text,
        "workspace_entry_id",
    )
    .unwrap_or_default();
    let preview_surface_text =
        hala_visualization_2d_extract_named_object(workspace_templates_text, "preview_surface");
    let preview_surface_id = preview_surface_text
        .and_then(|object_text| {
            hala_visualization_2d_json_string_field_owned(object_text, "surface_id")
        })
        .unwrap_or_default();
    let preview_surface_asset = preview_surface_text
        .and_then(|object_text| {
            hala_visualization_2d_json_string_field_owned(object_text, "asset_path")
        })
        .unwrap_or_default();
    let desktop_preview_asset = whole_machine_entries
        .iter()
        .find_map(|object_text| {
            let entry_id = hala_visualization_2d_json_string_field_owned(object_text, "entry_id")?;
            if entry_id == "desktop_shell.workspace" {
                hala_visualization_2d_json_string_field_owned(object_text, "default_preview_asset")
            } else {
                None
            }
        })
        .unwrap_or_default();
    let bridge_scope =
        hala_visualization_2d_json_string_array_field_owned(external_bridge_plan_text, "scope")
            .unwrap_or_default();
    let bridge_exit_conditions = hala_visualization_2d_json_string_array_field_owned(
        external_bridge_plan_text,
        "exit_conditions",
    )
    .unwrap_or_default();

    let missing_assets = VisualizationFoundationAssetValidationMissingAssets {
        manifest_assets: hala_visualization_2d_missing_named_assets(&asset_names, &manifest_assets),
        governance_assets: hala_visualization_2d_missing_named_assets(
            &asset_names,
            &governance_assets,
        ),
        supporting_assets: hala_visualization_2d_missing_named_assets(
            &asset_names,
            &supporting_assets,
        ),
    };
    let checks = VisualizationFoundationAssetValidationChecks {
        manifest_assets_registered: missing_assets.manifest_assets.is_empty(),
        governance_assets_registered: missing_assets.governance_assets.is_empty(),
        supporting_assets_registered: missing_assets.supporting_assets.is_empty(),
        public_capabilities_frozen: hala_visualization_2d_json_string_array_field_owned(
            manifest_text,
            "public_capabilities",
        )
        .unwrap_or_default()
            == public_capability_ids,
        internal_validation_capabilities_frozen:
            hala_visualization_2d_json_string_array_field_owned(
                manifest_text,
                "internal_validation_only_capabilities",
            )
            .unwrap_or_default()
                == internal_validation_capability_ids,
        acceptance_dimensions_frozen: acceptance_gate_dimensions
            == vec![
                "functional_completeness".to_string(),
                "numerical_stability".to_string(),
                "performance_ceiling".to_string(),
            ],
        public_samples_frozen: hala_visualization_2d_json_string_array_field_owned(
            manifest_text,
            "public_sample_ids",
        )
        .unwrap_or_default()
            == public_sample_ids,
        deliverable_categories_complete: deliverable_categories
            .iter()
            .cloned()
            .collect::<BTreeSet<_>>()
            == BTreeSet::from([
                "diagnostics".to_string(),
                "documentation".to_string(),
                "function".to_string(),
                "integration".to_string(),
                "performance".to_string(),
                "public_samples".to_string(),
                "templates".to_string(),
            ]),
        bridge_governance_frozen: hala_visualization_2d_json_string_field_owned(
            external_bridge_plan_text,
            "bridge_id",
        )
        .is_some()
            && hala_visualization_2d_json_string_field_owned(
                external_bridge_plan_text,
                "active_bridge",
            )
            .is_some()
            && !bridge_scope.is_empty()
            && hala_visualization_2d_json_string_field_owned(
                external_bridge_plan_text,
                "replacement_stage",
            )
            .as_deref()
                == Some("first_usable_capability")
            && !bridge_exit_conditions.is_empty(),
        formal_objects_frozen: formal_object_ids
            == vec![
                "chart_object".to_string(),
                "axis_config_table".to_string(),
                "series_style_archive".to_string(),
                "result_description_card".to_string(),
            ]
            && workspace_formal_object_ids == formal_object_ids,
        whole_machine_routes_frozen: whole_machine_entry_id == workspace_entry_id
            && whole_machine_route_ids
                == vec![
                    "desktop_shell.workspace".to_string(),
                    "task_scheduler".to_string(),
                    "project_space".to_string(),
                ],
        preview_surface_routed: preview_surface_id == "native_svg_preview_surface"
            && !preview_surface_asset.is_empty()
            && preview_surface_asset == desktop_preview_asset,
    };
    let passed = checks.manifest_assets_registered
        && checks.governance_assets_registered
        && checks.supporting_assets_registered
        && checks.public_capabilities_frozen
        && checks.internal_validation_capabilities_frozen
        && checks.acceptance_dimensions_frozen
        && checks.public_samples_frozen
        && checks.deliverable_categories_complete
        && checks.bridge_governance_frozen
        && checks.formal_objects_frozen
        && checks.whole_machine_routes_frozen
        && checks.preview_surface_routed;

    VisualizationFoundationAssetValidationSummary {
        version_tag: hala_visualization_2d_json_string_field_owned(manifest_text, "version_tag")
            .unwrap_or_default(),
        stage: hala_visualization_2d_json_string_field_owned(manifest_text, "stage")
            .unwrap_or_default(),
        asset_count: asset_map.len(),
        manifest_asset_count: manifest_assets.len(),
        public_capability_ids,
        internal_validation_capability_ids,
        public_sample_ids,
        internal_validation_sample_ids,
        formal_object_ids,
        whole_machine_route_ids,
        acceptance_gate_dimensions,
        deliverable_categories,
        preview_surface_id,
        preview_surface_asset,
        missing_assets,
        checks,
        passed,
    }
}

pub fn hala_visualization_2d_foundation_asset_validation_summary(
) -> VisualizationFoundationAssetValidationSummary {
    hala_visualization_2d_foundation_asset_validation_summary_from_assets(
        &hala_visualization_2d_assets(),
    )
}

fn hala_visualization_2d_foundation_asset_validation_missing_assets_json(
    missing_assets: &VisualizationFoundationAssetValidationMissingAssets,
) -> String {
    format!(
        concat!(
            "{{",
            "\"manifest_assets\": {}, ",
            "\"governance_assets\": {}, ",
            "\"supporting_assets\": {}",
            "}}"
        ),
        hala_visualization_2d_json_string_array(&missing_assets.manifest_assets),
        hala_visualization_2d_json_string_array(&missing_assets.governance_assets),
        hala_visualization_2d_json_string_array(&missing_assets.supporting_assets),
    )
}

fn hala_visualization_2d_foundation_asset_validation_checks_json(
    checks: &VisualizationFoundationAssetValidationChecks,
) -> String {
    format!(
        concat!(
            "{{",
            "\"manifest_assets_registered\": {}, ",
            "\"governance_assets_registered\": {}, ",
            "\"supporting_assets_registered\": {}, ",
            "\"public_capabilities_frozen\": {}, ",
            "\"internal_validation_capabilities_frozen\": {}, ",
            "\"acceptance_dimensions_frozen\": {}, ",
            "\"public_samples_frozen\": {}, ",
            "\"deliverable_categories_complete\": {}, ",
            "\"bridge_governance_frozen\": {}, ",
            "\"formal_objects_frozen\": {}, ",
            "\"whole_machine_routes_frozen\": {}, ",
            "\"preview_surface_routed\": {}",
            "}}"
        ),
        hala_visualization_2d_bool_name(checks.manifest_assets_registered),
        hala_visualization_2d_bool_name(checks.governance_assets_registered),
        hala_visualization_2d_bool_name(checks.supporting_assets_registered),
        hala_visualization_2d_bool_name(checks.public_capabilities_frozen),
        hala_visualization_2d_bool_name(checks.internal_validation_capabilities_frozen),
        hala_visualization_2d_bool_name(checks.acceptance_dimensions_frozen),
        hala_visualization_2d_bool_name(checks.public_samples_frozen),
        hala_visualization_2d_bool_name(checks.deliverable_categories_complete),
        hala_visualization_2d_bool_name(checks.bridge_governance_frozen),
        hala_visualization_2d_bool_name(checks.formal_objects_frozen),
        hala_visualization_2d_bool_name(checks.whole_machine_routes_frozen),
        hala_visualization_2d_bool_name(checks.preview_surface_routed),
    )
}

fn hala_visualization_2d_foundation_asset_validation_summary_json(
    summary: &VisualizationFoundationAssetValidationSummary,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"asset_count\": {},\n",
            "  \"manifest_asset_count\": {},\n",
            "  \"public_capability_ids\": {},\n",
            "  \"internal_validation_capability_ids\": {},\n",
            "  \"formal_object_ids\": {},\n",
            "  \"whole_machine_route_ids\": {},\n",
            "  \"public_sample_ids\": {},\n",
            "  \"internal_validation_sample_ids\": {},\n",
            "  \"acceptance_gate_dimensions\": {},\n",
            "  \"deliverable_categories\": {},\n",
            "  \"preview_surface_id\": \"{}\",\n",
            "  \"preview_surface_asset\": \"{}\",\n",
            "  \"missing_assets\": {},\n",
            "  \"checks\": {},\n",
            "  \"passed\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(&summary.version_tag),
        hala_visualization_2d_json_escape(&summary.stage),
        summary.asset_count,
        summary.manifest_asset_count,
        hala_visualization_2d_json_string_array(&summary.public_capability_ids),
        hala_visualization_2d_json_string_array(&summary.internal_validation_capability_ids),
        hala_visualization_2d_json_string_array(&summary.formal_object_ids),
        hala_visualization_2d_json_string_array(&summary.whole_machine_route_ids),
        hala_visualization_2d_json_string_array(&summary.public_sample_ids),
        hala_visualization_2d_json_string_array(&summary.internal_validation_sample_ids),
        hala_visualization_2d_json_string_array(&summary.acceptance_gate_dimensions),
        hala_visualization_2d_json_string_array(&summary.deliverable_categories),
        hala_visualization_2d_json_escape(&summary.preview_surface_id),
        hala_visualization_2d_json_escape(&summary.preview_surface_asset),
        hala_visualization_2d_foundation_asset_validation_missing_assets_json(
            &summary.missing_assets,
        ),
        hala_visualization_2d_foundation_asset_validation_checks_json(&summary.checks),
        hala_visualization_2d_bool_name(summary.passed),
    )
}

pub fn hala_visualization_2d_frozen_asset_alignment_report_from_assets<K, V>(
    assets: &BTreeMap<K, V>,
) -> VisualizationFrozenAssetAlignmentReport
where
    K: Ord + AsRef<str>,
    V: AsRef<str>,
{
    let expected_assets = hala_visualization_2d_assets()
        .into_iter()
        .map(|(name, payload)| (name.to_string(), payload.to_string()))
        .collect::<BTreeMap<_, _>>();
    let asset_map = assets
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();
    let comparison = hala_visualization_2d_compare_assets(&expected_assets, &asset_map);
    let changed_assets = comparison
        .changed
        .iter()
        .map(|entry| entry.asset_name.clone())
        .collect::<BTreeSet<_>>();
    let drifted_assets = comparison
        .changed
        .iter()
        .map(|entry| {
            let expected_payload = expected_assets
                .get(&entry.asset_name)
                .map(String::as_str)
                .unwrap_or("");
            let actual_payload = asset_map
                .get(&entry.asset_name)
                .map(String::as_str)
                .unwrap_or("");
            let expected_keys = hala_visualization_2d_top_level_json_fields(expected_payload)
                .into_iter()
                .collect::<BTreeSet<_>>();
            let actual_keys = hala_visualization_2d_top_level_json_fields(actual_payload)
                .into_iter()
                .collect::<BTreeSet<_>>();

            VisualizationFrozenAssetDriftEntry {
                asset_name: entry.asset_name.clone(),
                expected_digest: entry.left_digest.clone(),
                actual_digest: entry.right_digest.clone(),
                missing_top_level_fields: expected_keys.difference(&actual_keys).cloned().collect(),
                unexpected_top_level_fields: actual_keys
                    .difference(&expected_keys)
                    .cloned()
                    .collect(),
            }
        })
        .collect::<Vec<_>>();
    let aligned_assets = expected_assets
        .keys()
        .filter(|name| !comparison.removed.contains(*name) && !changed_assets.contains(*name))
        .cloned()
        .collect::<Vec<_>>();
    let passed =
        comparison.removed.is_empty() && comparison.added.is_empty() && drifted_assets.is_empty();

    VisualizationFrozenAssetAlignmentReport {
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        checked_assets: expected_assets.keys().cloned().collect(),
        aligned_assets,
        missing_assets: comparison.removed,
        unexpected_assets: comparison.added,
        drifted_assets,
        passed,
    }
}

pub fn hala_visualization_2d_frozen_asset_alignment_report(
) -> VisualizationFrozenAssetAlignmentReport {
    hala_visualization_2d_frozen_asset_alignment_report_from_assets(&hala_visualization_2d_assets())
}

fn hala_visualization_2d_frozen_asset_drift_entries_json(
    drifted_assets: &[VisualizationFrozenAssetDriftEntry],
) -> String {
    let mut json = String::from("[");
    for (index, entry) in drifted_assets.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            concat!(
                "\n    {{",
                "\"asset_name\": \"{}\", ",
                "\"expected_digest\": \"{}\", ",
                "\"actual_digest\": \"{}\", ",
                "\"missing_top_level_fields\": {}, ",
                "\"unexpected_top_level_fields\": {}",
                "}}"
            ),
            hala_visualization_2d_json_escape(&entry.asset_name),
            hala_visualization_2d_json_escape(&entry.expected_digest),
            hala_visualization_2d_json_escape(&entry.actual_digest),
            hala_visualization_2d_json_string_array(&entry.missing_top_level_fields),
            hala_visualization_2d_json_string_array(&entry.unexpected_top_level_fields),
        );
    }
    if !drifted_assets.is_empty() {
        json.push('\n');
    }
    json.push(']');
    json
}

fn hala_visualization_2d_frozen_asset_alignment_report_json(
    report: &VisualizationFrozenAssetAlignmentReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"checked_assets\": {},\n",
            "  \"aligned_assets\": {},\n",
            "  \"missing_assets\": {},\n",
            "  \"unexpected_assets\": {},\n",
            "  \"drifted_assets\": {},\n",
            "  \"passed\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(&report.version_tag),
        hala_visualization_2d_json_string_array(&report.checked_assets),
        hala_visualization_2d_json_string_array(&report.aligned_assets),
        hala_visualization_2d_json_string_array(&report.missing_assets),
        hala_visualization_2d_json_string_array(&report.unexpected_assets),
        hala_visualization_2d_frozen_asset_drift_entries_json(&report.drifted_assets),
        hala_visualization_2d_bool_name(report.passed),
    )
}

pub fn hala_visualization_2d_capability_commitments() -> Vec<VisualizationCapabilityCommitment> {
    hala_visualization_2d_object_array(
        VISUALIZATION_2D_CAPABILITY_COMMITMENTS_JSON,
        "capability_commitments",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(VisualizationCapabilityCommitment {
            capability_id: hala_visualization_2d_json_string_field_owned(
                object_text,
                "capability_id",
            )?,
            current_commitment: hala_visualization_2d_json_string_field_owned(
                object_text,
                "current_commitment",
            )?,
            delivery_stage: hala_visualization_2d_json_string_field_owned(
                object_text,
                "delivery_stage",
            )?,
            promotion_stage: match hala_visualization_2d_extract_named_value(
                object_text,
                "promotion_stage",
            ) {
                Some("null") => None,
                Some(_) => {
                    hala_visualization_2d_json_string_field_owned(object_text, "promotion_stage")
                }
                None => None,
            },
            workflow_scope: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "workflow_scope",
            )
            .unwrap_or_default(),
            evidence_assets: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "evidence_assets",
            )
            .unwrap_or_default(),
        })
    })
    .collect()
}

pub fn hala_visualization_2d_foundation_backflow_targets() -> Vec<String> {
    let declared = hala_visualization_2d_json_string_array_field_owned(
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        "foundation_backflow_targets",
    )
    .unwrap_or_default();
    if !declared.is_empty() {
        return declared;
    }

    HALA_VISUALIZATION_2D_FOUNDATION_BACKFLOW_TARGETS
        .iter()
        .map(|target| (*target).to_string())
        .collect()
}

pub fn hala_visualization_2d_public_sample_ids() -> Vec<String> {
    let declared = hala_visualization_2d_json_string_array_field_owned(
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        "public_sample_ids",
    )
    .unwrap_or_default();
    if !declared.is_empty() {
        return declared;
    }

    HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
        .iter()
        .map(|sample_id| (*sample_id).to_string())
        .collect()
}

pub fn hala_visualization_2d_stage_exit_criteria() -> Vec<String> {
    let declared = hala_visualization_2d_json_string_array_field_owned(
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        "stage_exit_criteria",
    )
    .unwrap_or_default();
    if !declared.is_empty() {
        return declared;
    }

    HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA
        .iter()
        .map(|criterion| (*criterion).to_string())
        .collect()
}

pub fn hala_visualization_2d_backflow_contract() -> VisualizationBackflowContract {
    let packet = visualization_2d_foundation_packet();
    let shared_reuse_points = hala_visualization_2d_object_array(
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        "shared_foundation_reuse_points",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(VisualizationBackflowReusePoint {
            reuse_id: hala_visualization_2d_json_string_field_owned(object_text, "reuse_id")?,
            foundation_owner: hala_visualization_2d_json_string_field_owned(
                object_text,
                "foundation_owner",
            )?,
            foundation_asset: hala_visualization_2d_json_string_field_owned(
                object_text,
                "foundation_asset",
            )?,
            reuse_kind: hala_visualization_2d_json_string_field_owned(object_text, "reuse_kind")?,
            purpose: hala_visualization_2d_json_string_field_owned(object_text, "purpose")?,
            required_objects: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "required_objects",
            )
            .unwrap_or_default(),
            workflow_lanes: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "workflow_lanes",
            )
            .unwrap_or_default(),
            diagnostic_tags: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "diagnostic_tags",
            )
            .unwrap_or_default(),
            writeback_target: hala_visualization_2d_json_string_field_owned(
                object_text,
                "writeback_target",
            )?,
            commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
        })
    })
    .collect();
    let workflow_relationships = hala_visualization_2d_object_array(
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        "workflow_relationships",
    )
    .into_iter()
    .filter_map(|object_text| {
        Some(VisualizationBackflowWorkflowRelationship {
            workflow_id: hala_visualization_2d_json_string_field_owned(object_text, "workflow_id")?,
            required_objects: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "required_objects",
            )
            .unwrap_or_default(),
            outputs: hala_visualization_2d_json_string_array_field_owned(object_text, "outputs")
                .unwrap_or_default(),
        })
    })
    .collect();
    let external_bridge_policy = match hala_visualization_2d_extract_named_object(
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        "external_bridge_policy",
    ) {
        Some(policy_text) => VisualizationExternalBridgePolicy {
            temporary_bridge_scope: hala_visualization_2d_json_string_field_owned(
                policy_text,
                "temporary_bridge_scope",
            )
            .unwrap_or_default(),
            replacement_plan: hala_visualization_2d_json_string_field_owned(
                policy_text,
                "replacement_plan",
            )
            .unwrap_or_default(),
            exit_condition: hala_visualization_2d_json_string_field_owned(
                policy_text,
                "exit_condition",
            )
            .unwrap_or_default(),
        },
        None => VisualizationExternalBridgePolicy::default(),
    };
    let mut shared_foundation_alignment = hala_visualization_2d_json_map_field(
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        "shared_foundation_alignment",
    );
    if shared_foundation_alignment.is_empty() {
        for (key, value) in packet.shared_foundation_alignment {
            shared_foundation_alignment.insert((*key).to_string(), (*value).to_string());
        }
    }

    VisualizationBackflowContract {
        packet: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "packet",
        )
        .unwrap_or_else(|| packet.packet.to_string()),
        topic: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "topic",
        )
        .unwrap_or_default(),
        workflow_stage: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "workflow_stage",
        )
        .unwrap_or_else(|| "foundation_frozen".to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        asset_path: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "asset_path",
        )
        .unwrap_or_else(|| "visualization_2d_backflow_contract".to_string()),
        foundation_freeze_ready: hala_visualization_2d_json_bool_field(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "foundation_freeze_ready",
        )
        .unwrap_or(false),
        writeback_rule: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "writeback_rule",
        )
        .unwrap_or_default(),
        foundation_backflow_targets: hala_visualization_2d_foundation_backflow_targets(),
        shared_reuse_points,
        required_reuse_kinds: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "required_reuse_kinds",
        )
        .unwrap_or_default(),
        workflow_relationships,
        integration_targets: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "integration_targets",
        )
        .unwrap_or_else(|| {
            packet
                .integration_targets
                .iter()
                .map(|target| (*target).to_string())
                .collect()
        }),
        shared_foundation_alignment,
        external_bridge_policy,
        supporting_assets: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
            "supporting_assets",
        )
        .unwrap_or_default(),
    }
}

fn hala_visualization_2d_parse_relationship_workflow(
    object_text: &str,
) -> Option<VisualizationRelationshipWorkflow> {
    Some(VisualizationRelationshipWorkflow {
        workflow_id: hala_visualization_2d_json_string_field_owned(object_text, "workflow_id")?,
        relationship_type: hala_visualization_2d_json_string_field_owned(
            object_text,
            "relationship_type",
        )?,
        frozen_objects: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "frozen_objects",
        )
        .unwrap_or_default(),
        outputs: hala_visualization_2d_json_string_array_field_owned(object_text, "outputs")
            .unwrap_or_default(),
        reference_profile: hala_visualization_2d_json_string_field_owned(
            object_text,
            "reference_profile",
        )?,
        integration_targets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "integration_targets",
        )
        .unwrap_or_default(),
        notes: hala_visualization_2d_json_string_field_owned(object_text, "notes")
            .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_reference_relationship(
    object_text: &str,
) -> Option<VisualizationReferenceRelationship> {
    Some(VisualizationReferenceRelationship {
        reference_profile: hala_visualization_2d_json_string_field_owned(
            object_text,
            "reference_profile",
        )?,
        relationship_type: hala_visualization_2d_json_string_field_owned(
            object_text,
            "relationship_type",
        )?,
        allowed_scope: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "allowed_scope",
        )
        .unwrap_or_default(),
        prohibited_scope: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "prohibited_scope",
        )
        .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_shared_foundation_relationship(
    object_text: &str,
) -> Option<VisualizationSharedFoundationRelationship> {
    Some(VisualizationSharedFoundationRelationship {
        foundation_id: hala_visualization_2d_json_string_field_owned(object_text, "foundation_id")?,
        reused_contracts: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "reused_contracts",
        )
        .unwrap_or_default(),
        prohibited_forks: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "prohibited_forks",
        )
        .unwrap_or_default(),
        rationale: hala_visualization_2d_json_string_field_owned(object_text, "rationale")
            .unwrap_or_default(),
    })
}

pub fn hala_visualization_2d_relationship_contracts() -> VisualizationRelationshipContracts {
    VisualizationRelationshipContracts {
        object_type: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "object_type",
        )
        .unwrap_or_else(|| "hala.visualization_2d_relationship_contracts".to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        stage: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "stage",
        )
        .unwrap_or_else(|| "foundation_frozen".to_string()),
        workflow_relationships: hala_visualization_2d_object_array(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "workflow_relationships",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_relationship_workflow)
        .collect(),
        reference_relationships: hala_visualization_2d_object_array(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "reference_relationships",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_reference_relationship)
        .collect(),
        shared_foundation_relationships: hala_visualization_2d_object_array(
            VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
            "shared_foundation_relationships",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_shared_foundation_relationship)
        .collect(),
    }
}

fn hala_visualization_2d_parse_diagnostic_tag_requirement(
    object_text: &str,
) -> Option<VisualizationDiagnosticTagRequirement> {
    Some(VisualizationDiagnosticTagRequirement {
        tag_id: hala_visualization_2d_json_string_field_owned(object_text, "tag_id")?,
        source: hala_visualization_2d_json_string_field_owned(object_text, "source")?,
        applies_to: hala_visualization_2d_json_string_array_field_owned(object_text, "applies_to")
            .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_diagnostic_code(
    object_text: &str,
) -> Option<VisualizationDiagnosticCode> {
    Some(VisualizationDiagnosticCode {
        code: hala_visualization_2d_json_string_field_owned(object_text, "code")?,
        severity: hala_visualization_2d_json_string_field_owned(object_text, "severity")?,
        trigger: hala_visualization_2d_json_string_field_owned(object_text, "trigger")?,
        formal_response: hala_visualization_2d_json_string_field_owned(
            object_text,
            "formal_response",
        )?,
    })
}

pub fn hala_visualization_2d_diagnostic_contracts() -> VisualizationDiagnosticContracts {
    VisualizationDiagnosticContracts {
        object_type: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "object_type",
        )
        .unwrap_or_else(|| "hala.visualization_2d_diagnostic_contracts".to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        stage: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "stage",
        )
        .unwrap_or_else(|| "foundation_frozen".to_string()),
        required_diagnostic_tags: hala_visualization_2d_object_array(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "required_diagnostic_tags",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_diagnostic_tag_requirement)
        .collect(),
        diagnostic_codes: hala_visualization_2d_object_array(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "diagnostic_codes",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_diagnostic_code)
        .collect(),
        error_model_rules: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "error_model_rules",
        )
        .unwrap_or_default(),
        acceptance_sample_required_tags: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
            "acceptance_sample_required_tags",
        )
        .unwrap_or_default(),
    }
}

fn hala_visualization_2d_parse_performance_baseline_profile(
    object_text: &str,
) -> Option<VisualizationPerformanceBaselineProfile> {
    Some(VisualizationPerformanceBaselineProfile {
        profile_id: hala_visualization_2d_json_string_field_owned(object_text, "profile_id")?,
        sample_id: hala_visualization_2d_json_string_field_owned(object_text, "sample_id")?,
        scenario: hala_visualization_2d_json_string_field_owned(object_text, "scenario")?,
        render_strategy_id: hala_visualization_2d_json_string_field_owned(
            object_text,
            "render_strategy_id",
        )?,
        peak_render_time_ms: hala_visualization_2d_json_number_field(
            object_text,
            "peak_render_time_ms",
        )?,
        regression_pass_rate: hala_visualization_2d_json_number_field(
            object_text,
            "regression_pass_rate",
        )?,
        performance_gate: hala_visualization_2d_json_string_field_owned(
            object_text,
            "performance_gate",
        )?,
        evidence_assets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "evidence_assets",
        )
        .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_hardware_evaluation_lane(
    object_text: &str,
) -> Option<VisualizationHardwareEvaluationLane> {
    Some(VisualizationHardwareEvaluationLane {
        lane_id: hala_visualization_2d_json_string_field_owned(object_text, "lane_id")?,
        current_commitment: hala_visualization_2d_json_string_field_owned(
            object_text,
            "current_commitment",
        )?,
        promotion_stage: hala_visualization_2d_json_string_field_owned(
            object_text,
            "promotion_stage",
        )?,
        benchmark_focus: hala_visualization_2d_json_string_field_owned(
            object_text,
            "benchmark_focus",
        )
        .unwrap_or_default(),
        promotion_rule: hala_visualization_2d_json_string_field_owned(
            object_text,
            "promotion_rule",
        )
        .unwrap_or_default(),
    })
}

pub fn hala_visualization_2d_performance_baseline() -> VisualizationPerformanceBaseline {
    VisualizationPerformanceBaseline {
        object_type: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "object_type",
        )
        .unwrap_or_else(|| "hala.visualization_2d_performance_baseline".to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        stage: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "stage",
        )
        .unwrap_or_else(|| "foundation_frozen".to_string()),
        baseline_profiles: hala_visualization_2d_object_array(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "baseline_profiles",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_performance_baseline_profile)
        .collect(),
        hardware_evaluation_lanes: hala_visualization_2d_object_array(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "hardware_evaluation_lanes",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_hardware_evaluation_lane)
        .collect(),
        mainline_promotion_policy: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
            "mainline_promotion_policy",
        )
        .unwrap_or_default(),
    }
}

pub fn hala_visualization_2d_external_bridge_plan() -> Visualization2DExternalBridgePlan {
    visualization_2d_foundation_packet().bridge_plan
}

fn hala_visualization_2d_parse_freeze_manifest_formal_object(
    object_text: &str,
) -> Option<VisualizationFreezeManifestFormalObject> {
    Some(VisualizationFreezeManifestFormalObject {
        object_id: hala_visualization_2d_json_string_field_owned(object_text, "object_id")?,
        display_name: hala_visualization_2d_json_string_field_owned(object_text, "display_name")?,
        asset_path: hala_visualization_2d_json_string_field_owned(object_text, "asset_path")?,
        commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
        required_by_workflows: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_by_workflows",
        )
        .unwrap_or_default(),
        integration_targets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "integration_targets",
        )
        .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_freeze_manifest_asset_pack(
    object_text: &str,
) -> Option<VisualizationFreezeManifestFormalAssetPack> {
    Some(VisualizationFreezeManifestFormalAssetPack {
        pack_id: hala_visualization_2d_json_string_field_owned(object_text, "pack_id")?,
        asset_path: hala_visualization_2d_json_string_field_owned(object_text, "asset_path")?,
        contained_assets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "contained_assets",
        )
        .unwrap_or_default(),
        reuse_workflows: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "reuse_workflows",
        )
        .unwrap_or_default(),
        commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
    })
}

fn hala_visualization_2d_parse_freeze_manifest_workflow(
    object_text: &str,
) -> Option<VisualizationFreezeManifestWorkflow> {
    Some(VisualizationFreezeManifestWorkflow {
        workflow_id: hala_visualization_2d_json_string_field_owned(object_text, "workflow_id")?,
        display_name: hala_visualization_2d_json_string_field_owned(object_text, "display_name")?,
        required_objects: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_objects",
        )
        .unwrap_or_default(),
        outputs: hala_visualization_2d_json_string_array_field_owned(object_text, "outputs")
            .unwrap_or_default(),
        commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
        reference_profile: hala_visualization_2d_json_string_field_owned(
            object_text,
            "reference_profile",
        )?,
    })
}

fn hala_visualization_2d_parse_freeze_manifest_template_asset(
    object_text: &str,
) -> Option<VisualizationFreezeManifestTemplateAsset> {
    Some(VisualizationFreezeManifestTemplateAsset {
        template_id: hala_visualization_2d_json_string_field_owned(object_text, "template_id")?,
        scenario: hala_visualization_2d_json_string_field_owned(object_text, "scenario")?,
        workflow_id: hala_visualization_2d_json_string_field_owned(object_text, "workflow_id")?,
        asset_path: hala_visualization_2d_json_string_field_owned(object_text, "asset_path")?,
        commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
        reference_profile: hala_visualization_2d_json_string_field_owned(
            object_text,
            "reference_profile",
        )?,
        public_example: hala_visualization_2d_json_bool_field(object_text, "public_example")
            .unwrap_or(false),
    })
}

fn hala_visualization_2d_parse_freeze_manifest_stage_deliverable(
    object_text: &str,
) -> Option<VisualizationFreezeManifestStageDeliverable> {
    Some(VisualizationFreezeManifestStageDeliverable {
        deliverable_id: hala_visualization_2d_json_string_field_owned(
            object_text,
            "deliverable_id",
        )?,
        category: hala_visualization_2d_json_string_field_owned(object_text, "category")?,
        asset_path: hala_visualization_2d_json_string_field_owned(object_text, "asset_path")?,
        stage: hala_visualization_2d_json_string_field_owned(object_text, "stage")?,
        commitment: hala_visualization_2d_json_string_field_owned(object_text, "commitment")?,
        audience: hala_visualization_2d_json_string_array_field_owned(object_text, "audience")
            .unwrap_or_default(),
    })
}

pub fn hala_visualization_2d_foundation_freeze_manifest() -> VisualizationFoundationFreezeManifest {
    let packet = visualization_2d_foundation_packet();

    let asset_files = hala_visualization_2d_json_string_array_field_owned(
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        "asset_files",
    )
    .unwrap_or_else(|| {
        hala_visualization_2d_asset_names()
            .iter()
            .map(|name| (*name).to_string())
            .collect()
    });

    let mut formal_governance_assets = hala_visualization_2d_json_map_field(
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        "formal_governance_assets",
    );
    if formal_governance_assets.is_empty() {
        formal_governance_assets.insert(
            "capability_commitments".to_string(),
            "visualization_2d_capability_commitments".to_string(),
        );
        formal_governance_assets.insert(
            "backflow_contract".to_string(),
            "visualization_2d_backflow_contract".to_string(),
        );
        formal_governance_assets.insert(
            "relationship_contracts".to_string(),
            "visualization_2d_relationship_contracts".to_string(),
        );
        formal_governance_assets.insert(
            "diagnostic_contracts".to_string(),
            "visualization_2d_diagnostic_contracts".to_string(),
        );
        formal_governance_assets.insert(
            "performance_baseline".to_string(),
            "visualization_2d_performance_baseline".to_string(),
        );
        formal_governance_assets.insert(
            "workspace_templates".to_string(),
            "visualization_2d_workspace_templates".to_string(),
        );
    }

    let formal_objects = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_objects",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_freeze_manifest_formal_object)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            packet
                .formal_objects
                .iter()
                .map(|object| VisualizationFreezeManifestFormalObject {
                    object_id: object.object_id.to_string(),
                    display_name: object.display_name.to_string(),
                    asset_path: object.asset_path.to_string(),
                    commitment: hala_visualization_2d_commitment_name(object.commitment)
                        .to_string(),
                    required_by_workflows: object
                        .required_by_workflows
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    integration_targets: object
                        .integration_targets
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                })
                .collect()
        } else {
            parsed
        }
    };

    let formal_asset_packs = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "formal_asset_packs",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_freeze_manifest_asset_pack)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            packet
                .formal_asset_packs
                .iter()
                .map(|pack| VisualizationFreezeManifestFormalAssetPack {
                    pack_id: pack.pack_id.to_string(),
                    asset_path: pack.asset_path.to_string(),
                    contained_assets: pack
                        .contained_assets
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    reuse_workflows: pack
                        .reuse_workflows
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    commitment: hala_visualization_2d_commitment_name(pack.commitment).to_string(),
                })
                .collect()
        } else {
            parsed
        }
    };

    let workflows_served = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workflows_served",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_freeze_manifest_workflow)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            packet
                .workflows
                .iter()
                .map(|workflow| VisualizationFreezeManifestWorkflow {
                    workflow_id: workflow.workflow_id.to_string(),
                    display_name: workflow.display_name.to_string(),
                    required_objects: workflow
                        .required_objects
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    outputs: workflow
                        .outputs
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    commitment: hala_visualization_2d_commitment_name(workflow.commitment)
                        .to_string(),
                    reference_profile: workflow.reference_profile.to_string(),
                })
                .collect()
        } else {
            parsed
        }
    };

    let template_assets = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "template_assets",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_freeze_manifest_template_asset)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            packet
                .template_assets
                .iter()
                .map(|template| VisualizationFreezeManifestTemplateAsset {
                    template_id: template.template_id.to_string(),
                    scenario: template.scenario.to_string(),
                    workflow_id: template.workflow_id.to_string(),
                    asset_path: template.asset_path.to_string(),
                    commitment: hala_visualization_2d_commitment_name(template.commitment)
                        .to_string(),
                    reference_profile: template.reference_profile.to_string(),
                    public_example: template.public_example,
                })
                .collect()
        } else {
            parsed
        }
    };

    let stage_deliverables = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_deliverables",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_freeze_manifest_stage_deliverable)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            packet
                .stage_deliverables
                .iter()
                .map(|deliverable| VisualizationFreezeManifestStageDeliverable {
                    deliverable_id: deliverable.deliverable_id.to_string(),
                    category: deliverable.category.to_string(),
                    asset_path: deliverable.asset_path.to_string(),
                    stage: hala_visualization_2d_stage_name(deliverable.stage).to_string(),
                    commitment: hala_visualization_2d_commitment_name(deliverable.commitment)
                        .to_string(),
                    audience: deliverable
                        .audience
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                })
                .collect()
        } else {
            parsed
        }
    };

    let mut shared_foundation_alignment = hala_visualization_2d_json_map_field(
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        "shared_foundation_alignment",
    );
    if shared_foundation_alignment.is_empty() {
        for (key, value) in packet.shared_foundation_alignment {
            shared_foundation_alignment.insert((*key).to_string(), (*value).to_string());
        }
    }

    VisualizationFoundationFreezeManifest {
        object_type: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "object_type",
        )
        .unwrap_or_else(|| "hala.visualization_2d_foundation_freeze_manifest".to_string()),
        packet: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "packet",
        )
        .unwrap_or_else(|| packet.packet.to_string()),
        stage: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage",
        )
        .unwrap_or_else(|| hala_visualization_2d_stage_name(packet.stage).to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| packet.version_tag.to_string()),
        asset_files,
        formal_governance_assets,
        public_capabilities: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "public_capabilities",
        )
        .unwrap_or_else(|| {
            packet
                .public_capabilities
                .iter()
                .map(|capability| (*capability).to_string())
                .collect()
        }),
        internal_validation_only_capabilities: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "internal_validation_only_capabilities",
        )
        .unwrap_or_else(|| {
            packet
                .internal_validation_capabilities
                .iter()
                .map(|capability| (*capability).to_string())
                .collect()
        }),
        formal_objects,
        formal_asset_packs,
        workflows_served,
        template_assets,
        stage_deliverables,
        asset_paths: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "asset_paths",
        )
        .unwrap_or_else(|| {
            packet
                .asset_paths
                .iter()
                .map(|path| (*path).to_string())
                .collect()
        }),
        integration_targets: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "integration_targets",
        )
        .unwrap_or_else(|| {
            packet
                .integration_targets
                .iter()
                .map(|target| (*target).to_string())
                .collect()
        }),
        shared_foundation_alignment,
        reference_profiles: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "reference_profiles",
        )
        .unwrap_or_else(|| {
            packet
                .reference_profiles
                .iter()
                .map(|profile| (*profile).to_string())
                .collect()
        }),
        workspace_entry_id: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "workspace_entry_id",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID.to_string()),
        backflow_contract_asset: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "backflow_contract_asset",
        )
        .unwrap_or_else(|| "visualization_2d_backflow_contract".to_string()),
        foundation_backflow_targets: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "foundation_backflow_targets",
        )
        .unwrap_or_else(hala_visualization_2d_foundation_backflow_targets),
        public_sample_ids: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "public_sample_ids",
        )
        .unwrap_or_else(hala_visualization_2d_public_sample_ids),
        stage_exit_criteria: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "stage_exit_criteria",
        )
        .unwrap_or_else(hala_visualization_2d_stage_exit_criteria),
        hardware_evaluation_lanes: hala_visualization_2d_json_string_array_field_owned(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "hardware_evaluation_lanes",
        )
        .unwrap_or_else(|| {
            packet
                .hardware_evaluation_lanes
                .iter()
                .map(|lane| (*lane).to_string())
                .collect()
        }),
        external_bridge_count: hala_visualization_2d_object_array(
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
            "external_bridges",
        )
        .len(),
    }
}

fn hala_visualization_2d_parse_workspace_formal_object_template(
    object_text: &str,
) -> Option<VisualizationWorkspaceFormalObjectTemplate> {
    Some(VisualizationWorkspaceFormalObjectTemplate {
        template_id: hala_visualization_2d_json_string_field_owned(object_text, "template_id")?,
        object_id: hala_visualization_2d_json_string_field_owned(object_text, "object_id")?,
        asset_kind: hala_visualization_2d_json_string_field_owned(object_text, "asset_kind")?,
        schema_version: hala_visualization_2d_json_u32_field(object_text, "schema_version")
            .unwrap_or(0),
        required_fields: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_fields",
        )
        .unwrap_or_default(),
        diagnostic_tags: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "diagnostic_tags",
        )
        .unwrap_or_default(),
        integration_targets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "integration_targets",
        )
        .unwrap_or_default(),
        runtime_alignment: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "runtime_alignment",
        )
        .unwrap_or_default(),
        entry_fields: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "entry_fields",
        )
        .unwrap_or_default(),
        explanation_reference_profiles: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "explanation_reference_profiles",
        )
        .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_workspace_package_template(
    object_text: &str,
) -> Option<VisualizationWorkspacePackageTemplate> {
    Some(VisualizationWorkspacePackageTemplate {
        template_id: hala_visualization_2d_json_string_field_owned(object_text, "template_id")?,
        asset_kind: hala_visualization_2d_json_string_field_owned(object_text, "asset_kind")?,
        required_objects: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_objects",
        )
        .unwrap_or_default(),
        required_fields: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_fields",
        )
        .unwrap_or_default(),
        workspace_record_kind: hala_visualization_2d_json_string_field_owned(
            object_text,
            "workspace_record_kind",
        ),
        runtime_alignment: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "runtime_alignment",
        )
        .unwrap_or_default(),
    })
}

fn hala_visualization_2d_parse_workspace_whole_machine_entry(
    object_text: &str,
) -> Option<VisualizationWorkspaceWholeMachineEntry> {
    Some(VisualizationWorkspaceWholeMachineEntry {
        entry_id: hala_visualization_2d_json_string_field_owned(object_text, "entry_id")?,
        accepted_record_kinds: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "accepted_record_kinds",
        )
        .unwrap_or_default(),
        default_preview_asset: hala_visualization_2d_json_string_field_owned(
            object_text,
            "default_preview_asset",
        ),
        required_assets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_assets",
        )
        .unwrap_or_default(),
        required_contract_assets: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_contract_assets",
        )
        .unwrap_or_default(),
        required_diagnostic_tags: hala_visualization_2d_json_string_array_field_owned(
            object_text,
            "required_diagnostic_tags",
        )
        .unwrap_or_default(),
    })
}

pub fn hala_visualization_2d_workspace_templates() -> VisualizationWorkspaceTemplates {
    let whole_machine_entries = {
        let parsed = hala_visualization_2d_object_array(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "whole_machine_entries",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_workspace_whole_machine_entry)
        .collect::<Vec<_>>();
        if parsed.is_empty() {
            typed_visualization_2d_whole_machine_routes()
                .iter()
                .map(|route| VisualizationWorkspaceWholeMachineEntry {
                    entry_id: route.entry_id.to_string(),
                    accepted_record_kinds: route
                        .accepted_record_kinds
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    default_preview_asset: route.default_preview_asset.map(|item| item.to_string()),
                    required_assets: route
                        .required_assets
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    required_contract_assets: route
                        .required_contract_assets
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                    required_diagnostic_tags: route
                        .required_diagnostic_tags
                        .iter()
                        .map(|item| (*item).to_string())
                        .collect(),
                })
                .collect()
        } else {
            parsed
        }
    };

    let preview_surface = match hala_visualization_2d_extract_named_object(
        VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
        "preview_surface",
    ) {
        Some(object_text) => VisualizationWorkspacePreviewSurface {
            surface_id: hala_visualization_2d_json_string_field_owned(object_text, "surface_id")
                .unwrap_or_default(),
            asset_path: hala_visualization_2d_json_string_field_owned(object_text, "asset_path")
                .unwrap_or_default(),
            bridge_exit_conditions: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "bridge_exit_conditions",
            )
            .unwrap_or_default(),
            required_contract_assets: hala_visualization_2d_json_string_array_field_owned(
                object_text,
                "required_contract_assets",
            )
            .unwrap_or_default(),
        },
        None => {
            let contract = typed_visualization_2d_preview_surface_contract();
            VisualizationWorkspacePreviewSurface {
                surface_id: contract.surface_id.to_string(),
                asset_path: contract.asset_path.to_string(),
                bridge_exit_conditions: contract
                    .bridge_exit_conditions
                    .iter()
                    .map(|item| (*item).to_string())
                    .collect(),
                required_contract_assets: contract
                    .required_contract_assets
                    .iter()
                    .map(|item| (*item).to_string())
                    .collect(),
            }
        }
    };

    VisualizationWorkspaceTemplates {
        object_type: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "object_type",
        )
        .unwrap_or_else(|| "hala.visualization_2d_workspace_templates".to_string()),
        version_tag: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "version_tag",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string()),
        workspace_entry_id: hala_visualization_2d_json_string_field_owned(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "workspace_entry_id",
        )
        .unwrap_or_else(|| HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID.to_string()),
        foundation_assets: hala_visualization_2d_json_map_field(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "foundation_assets",
        ),
        formal_object_templates: hala_visualization_2d_object_array(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "formal_object_templates",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_workspace_formal_object_template)
        .collect(),
        package_templates: hala_visualization_2d_object_array(
            VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
            "package_templates",
        )
        .into_iter()
        .filter_map(hala_visualization_2d_parse_workspace_package_template)
        .collect(),
        whole_machine_entries,
        preview_surface,
    }
}

pub fn hala_visualization_2d_workspace_formal_object_template(
    object_id: &str,
) -> io::Result<VisualizationWorkspaceFormalObjectTemplate> {
    hala_visualization_2d_workspace_formal_object_template_ref(
        &hala_visualization_2d_workspace_templates(),
        object_id,
    )
    .cloned()
    .ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!(
                "visualization workspace templates missing formal object template: {object_id}"
            ),
        )
    })
}

pub fn hala_visualization_2d_workspace_package_template(
    template_id: Option<&str>,
    workspace_record_kind: Option<&str>,
) -> io::Result<VisualizationWorkspacePackageTemplate> {
    match (template_id, workspace_record_kind) {
        (Some(_), Some(_)) | (None, None) => Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "template_id or workspace_record_kind must be provided",
        )),
        (Some(template_id), None) => hala_visualization_2d_workspace_package_template_ref(
            &hala_visualization_2d_workspace_templates(),
            template_id,
        )
        .cloned()
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!(
                    "visualization workspace templates missing package template: {template_id}"
                ),
            )
        }),
        (None, Some(workspace_record_kind)) => hala_visualization_2d_workspace_templates()
            .package_templates
            .iter()
            .find(|template| {
                template.workspace_record_kind.as_deref() == Some(workspace_record_kind)
            })
            .cloned()
            .ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::NotFound,
                    format!(
                        "visualization workspace templates missing package template for workspace record kind: {workspace_record_kind}"
                    ),
                )
            }),
    }
}

pub fn hala_visualization_2d_workspace_whole_machine_entry(
    entry_id: &str,
) -> io::Result<VisualizationWorkspaceWholeMachineEntry> {
    hala_visualization_2d_workspace_templates()
        .whole_machine_entries
        .iter()
        .find(|entry| entry.entry_id == entry_id)
        .cloned()
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!(
                    "visualization workspace templates missing whole-machine route: {entry_id}"
                ),
            )
        })
}

pub fn hala_visualization_2d_whole_machine_commitment() -> Visualization2DWholeMachineCommitment {
    typed_visualization_2d_whole_machine_commitment()
}

pub fn hala_visualization_2d_external_bridges() -> Vec<Visualization2DExternalBridge> {
    visualization_2d_foundation_packet()
        .external_bridges
        .to_vec()
}

pub fn hala_visualization_2d_workspace_entry(public_only: bool) -> Visualization2DWorkspaceEntry {
    typed_visualization_2d_workspace_entry(public_only)
}

fn hala_visualization_2d_workspace_surface_archive_assets() -> BTreeMap<String, String> {
    [
        (
            "chart_object".to_string(),
            "visualization_result_object_pack/chart_object.json".to_string(),
        ),
        (
            "result_description_card".to_string(),
            "visualization_result_object_pack/result_description_card.json".to_string(),
        ),
        (
            "plot_result_package".to_string(),
            "visualization_result_object_pack/plot_result_package.json".to_string(),
        ),
        (
            "axis_config_table".to_string(),
            "render_scene_cache_pack/axis_config_table.json".to_string(),
        ),
        (
            "series_style_archive".to_string(),
            "render_scene_cache_pack/series_style_archive.json".to_string(),
        ),
        (
            "template_validation_report".to_string(),
            "validation/template_validation_report.json".to_string(),
        ),
        (
            "plot_scene_cache".to_string(),
            "render_scene_cache_pack/plot_scene_cache.json".to_string(),
        ),
        (
            "acceptance_report".to_string(),
            "visual_regression_gallery/acceptance_report.json".to_string(),
        ),
        (
            "plot_preview_svg".to_string(),
            "visual_regression_gallery/plot_preview.svg".to_string(),
        ),
        (
            "gallery_entry".to_string(),
            "visual_regression_gallery/gallery_entry.json".to_string(),
        ),
    ]
    .into_iter()
    .collect()
}

fn hala_visualization_2d_archive_asset_relative_path(asset_name: &str) -> io::Result<String> {
    let asset_path = hala_visualization_2d_asset_path(asset_name)?.ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("visualization asset path missing for asset: {asset_name}"),
        )
    })?;
    let file_name = Path::new(&asset_path).file_name().ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!("visualization asset path missing file name: {asset_path}"),
        )
    })?;
    Ok(format!("assets/{}", file_name.to_string_lossy()))
}

fn hala_visualization_2d_workspace_surface_records_map(
    public_only: bool,
) -> io::Result<BTreeMap<String, VisualizationWorkspaceSurfaceRecord>> {
    let workspace_entry = hala_visualization_2d_workspace_entry(public_only);
    let workflow_names = hala_visualization_2d_workflow_bundle_names_filtered(public_only);
    let sample_id = hala_visualization_2d_workspace_surface_sample_name(&workflow_names)
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization workspace archive requires at least one acceptance sample",
            )
        })?;

    Ok(BTreeMap::from([
        (
            "chart_object".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_chart_object".to_string(),
                sample_id: sample_id.to_string(),
                asset: "visualization_result_object_pack/chart_object.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "axis_config_table".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_axis_config_table".to_string(),
                sample_id: sample_id.to_string(),
                asset: "render_scene_cache_pack/axis_config_table.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "series_style_archive".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_series_style_archive".to_string(),
                sample_id: sample_id.to_string(),
                asset: "render_scene_cache_pack/series_style_archive.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "result_description_card".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_result_description_card".to_string(),
                sample_id: sample_id.to_string(),
                asset: "visualization_result_object_pack/result_description_card.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "acceptance_report".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_acceptance_report".to_string(),
                sample_id: sample_id.to_string(),
                asset: "visual_regression_gallery/acceptance_report.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "gallery_entry".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_gallery_entry".to_string(),
                sample_id: sample_id.to_string(),
                asset: "visual_regression_gallery/gallery_entry.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "preview_surface".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_preview_surface".to_string(),
                sample_id: sample_id.to_string(),
                asset: workspace_entry.preview_surface.asset_path.to_string(),
                surface_id: Some(workspace_entry.preview_surface.surface_id.to_string()),
            },
        ),
        (
            "result_object_package".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_result_object_package".to_string(),
                sample_id: sample_id.to_string(),
                asset: "visualization_result_object_pack/plot_result_package.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "scene_cache_package".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_scene_cache_package".to_string(),
                sample_id: sample_id.to_string(),
                asset: "render_scene_cache_pack/plot_scene_cache.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "template_validation_report".to_string(),
            VisualizationWorkspaceSurfaceRecord {
                kind: "visualization_2d_template_validation_report".to_string(),
                sample_id: sample_id.to_string(),
                asset: "validation/template_validation_report.json".to_string(),
                surface_id: None,
            },
        ),
    ]))
}

pub fn hala_visualization_2d_workspace_surface_records(
    public_only: bool,
) -> io::Result<BTreeMap<String, VisualizationWorkspaceSurfaceRecord>> {
    hala_visualization_2d_workspace_surface_records_map(public_only)
}

pub fn hala_visualization_2d_workspace_surface_record(
    record_id: &str,
    public_only: bool,
) -> io::Result<VisualizationWorkspaceSurfaceRecord> {
    hala_visualization_2d_workspace_surface_records_map(public_only)?
        .remove(record_id)
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!(
                    "visualization workspace surface record missing archive record: {record_id}"
                ),
            )
        })
}

fn hala_visualization_2d_workspace_archive_written_paths(
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let workflow_bundle_names = hala_visualization_2d_workflow_bundle_names_filtered(public_only);
    let sample_pack_names = hala_visualization_2d_regression_sample_packs_filtered(public_only)?
        .into_keys()
        .collect::<Vec<_>>();
    let mut written = BTreeMap::new();

    for asset_name in hala_visualization_2d_asset_names() {
        written.insert(
            format!("asset:{asset_name}"),
            hala_visualization_2d_archive_asset_relative_path(asset_name)?,
        );
    }
    for (filename, _payload, key) in hala_visualization_2d_foundation_archive_metadata_payloads()? {
        written.insert(key.to_string(), filename.to_string());
    }
    written.insert(
        "workspace_entry".to_string(),
        "workspace_entry.json".to_string(),
    );
    written.insert(
        "workspace_records".to_string(),
        "workspace_records.json".to_string(),
    );
    for name in workflow_bundle_names {
        written.insert(
            format!("workflow_bundle:{name}"),
            format!("workflow_bundles/{name}.json"),
        );
    }
    for name in sample_pack_names {
        written.insert(
            format!("sample_pack:{name}"),
            format!("sample_packs/{name}.json"),
        );
    }
    for (key, value) in hala_visualization_2d_workspace_surface_archive_assets() {
        written.insert(format!("workspace_surface:{key}"), value);
    }

    Ok(written)
}

fn hala_visualization_2d_workspace_archive_manifest_from_written(
    written: &BTreeMap<String, String>,
    root: &Path,
    public_only: bool,
    workspace_surface_sample_id: Option<&str>,
    archived_sample_ids: &[String],
) -> io::Result<VisualizationWorkspaceArchiveManifest> {
    let mut governance_assets = BTreeMap::new();
    let mut metadata_assets = BTreeMap::new();
    let mut workspace_assets = BTreeMap::new();
    let mut workflow_bundle_assets = BTreeMap::new();
    let mut sample_pack_assets = BTreeMap::new();
    let mut workspace_surface_assets = BTreeMap::new();

    let metadata_keys = BTreeSet::from([
        "asset_manifest",
        "formal_objects",
        "foundation_manifest",
        "foundation_packet",
        "foundation_readiness",
        "foundation_asset_validation_summary",
        "frozen_asset_alignment_report",
        "phase_progression",
        "first_usable_readiness_report",
        "stage_deliverables",
        "template_assets",
    ]);

    for (key, path) in written {
        let relative_path = hala_visualization_2d_archive_relative_path(root, Path::new(path))?;
        if let Some(asset_name) = key.strip_prefix("asset:") {
            governance_assets.insert(asset_name.to_string(), relative_path);
        } else if let Some(workflow_name) = key.strip_prefix("workflow_bundle:") {
            workflow_bundle_assets.insert(workflow_name.to_string(), relative_path);
        } else if let Some(sample_name) = key.strip_prefix("sample_pack:") {
            sample_pack_assets.insert(sample_name.to_string(), relative_path);
        } else if let Some(surface_key) = key.strip_prefix("workspace_surface:") {
            workspace_surface_assets.insert(surface_key.to_string(), relative_path);
        } else if metadata_keys.contains(key.as_str()) {
            metadata_assets.insert(key.clone(), relative_path);
        } else if key == "workspace_entry" || key == "workspace_records" {
            workspace_assets.insert(key.clone(), relative_path);
        }
    }

    let sample_archive_roots = archived_sample_ids
        .iter()
        .map(|sample_id| (sample_id.clone(), format!("samples/{sample_id}")))
        .collect::<BTreeMap<_, _>>();
    let archive_entry_count = governance_assets.len()
        + metadata_assets.len()
        + workspace_assets.len()
        + workflow_bundle_assets.len()
        + sample_pack_assets.len()
        + sample_archive_roots.len()
        + workspace_surface_assets.len();

    Ok(VisualizationWorkspaceArchiveManifest {
        object_type: "hala.visualization_2d_workspace_archive_manifest".to_string(),
        packet: HALA_VISUALIZATION_2D_FOUNDATION_PACKET.to_string(),
        stage: Visualization2DStage::FoundationFrozen,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string(),
        archive_manifest_asset: "archive_manifest.json".to_string(),
        public_only,
        workspace_surface_sample_id: workspace_surface_sample_id.map(str::to_string),
        archived_sample_ids: archived_sample_ids.to_vec(),
        workspace_assets,
        workflow_bundle_assets,
        sample_pack_assets,
        sample_archive_roots,
        workspace_surface_assets,
        metadata_assets,
        governance_assets,
        archive_entry_count,
    })
}

pub fn hala_visualization_2d_workspace_archive_manifest(
    public_only: bool,
) -> io::Result<VisualizationWorkspaceArchiveManifest> {
    let archived_sample_ids = hala_visualization_2d_regression_sample_packs_filtered(public_only)?
        .into_keys()
        .collect::<Vec<_>>();
    let workflow_bundle_names = hala_visualization_2d_workflow_bundle_names_filtered(public_only);
    let workspace_surface_sample_id =
        hala_visualization_2d_workspace_surface_sample_name(&workflow_bundle_names);
    let root = Path::new("__hala_vis2d_workspace_archive_manifest__");
    let written = hala_visualization_2d_workspace_archive_written_paths(public_only)?
        .into_iter()
        .map(|(key, relative_path)| {
            (
                key,
                root.join(relative_path)
                    .to_string_lossy()
                    .replace('\\', "/"),
            )
        })
        .collect::<BTreeMap<_, _>>();

    hala_visualization_2d_workspace_archive_manifest_from_written(
        &written,
        root,
        public_only,
        workspace_surface_sample_id,
        &archived_sample_ids,
    )
}

pub fn hala_visualization_2d_workspace_archive_assets(
    asset_group: &str,
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let manifest = hala_visualization_2d_workspace_archive_manifest(public_only)?;
    match asset_group {
        "workspace_assets" => Ok(manifest.workspace_assets),
        "workflow_bundle_assets" => Ok(manifest.workflow_bundle_assets),
        "sample_pack_assets" => Ok(manifest.sample_pack_assets),
        "sample_archive_roots" => Ok(manifest.sample_archive_roots),
        "workspace_surface_assets" => Ok(manifest.workspace_surface_assets),
        "metadata_assets" => Ok(manifest.metadata_assets),
        "governance_assets" => Ok(manifest.governance_assets),
        _ => Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            format!("visualization workspace archive manifest missing asset group: {asset_group}"),
        )),
    }
}

pub fn hala_visualization_2d_workspace_archive_asset(
    asset_group: &str,
    asset_id: &str,
    public_only: bool,
) -> io::Result<String> {
    hala_visualization_2d_workspace_archive_assets(asset_group, public_only)?
        .remove(asset_id)
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::NotFound,
                format!(
                    "visualization workspace archive manifest missing {asset_group} entry: {asset_id}"
                ),
            )
        })
}

pub fn hala_visualization_2d_compare_assets<K, V>(
    left: &BTreeMap<K, V>,
    right: &BTreeMap<K, V>,
) -> VisualizationAssetComparison
where
    K: Ord + AsRef<str>,
    V: AsRef<str>,
{
    let left_map = left
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();
    let right_map = right
        .iter()
        .map(|(name, value)| (name.as_ref().to_string(), value.as_ref().to_string()))
        .collect::<BTreeMap<_, _>>();

    let left_names = left_map.keys().cloned().collect::<BTreeSet<_>>();
    let right_names = right_map.keys().cloned().collect::<BTreeSet<_>>();
    let mut changed = Vec::new();

    for name in left_names.intersection(&right_names) {
        let left_value = &left_map[name];
        let right_value = &right_map[name];
        if left_value != right_value {
            changed.push(VisualizationAssetDiffEntry {
                asset_name: name.clone(),
                left_digest: hala_visualization_2d_sha256_hex(left_value),
                right_digest: hala_visualization_2d_sha256_hex(right_value),
            });
        }
    }

    VisualizationAssetComparison {
        added: right_names.difference(&left_names).cloned().collect(),
        removed: left_names.difference(&right_names).cloned().collect(),
        changed,
    }
}

pub fn hala_visualization_2d_formal_objects() -> io::Result<Vec<VisualizationFormalObjectAsset>> {
    let packet = visualization_2d_foundation_packet();
    let mut objects = Vec::new();

    for object in packet.formal_objects {
        objects.push(VisualizationFormalObjectAsset {
            object_id: object.object_id,
            display_name: object.display_name,
            asset_path: object.asset_path.to_string(),
            commitment: hala_visualization_2d_commitment_name(object.commitment).to_string(),
            required_by_workflows: object
                .required_by_workflows
                .iter()
                .map(|item| (*item).to_string())
                .collect(),
            integration_targets: object
                .integration_targets
                .iter()
                .map(|item| (*item).to_string())
                .collect(),
            version: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            digest: hala_visualization_2d_formal_object_digest(object),
        });
    }

    Ok(objects)
}

fn hala_visualization_2d_acceptance_sample_names_filtered(public_only: bool) -> Vec<String> {
    visualization_2d_foundation_packet()
        .acceptance_samples
        .iter()
        .filter(|sample| !public_only || sample.public_example)
        .map(|sample| sample.sample_id.to_string())
        .collect()
}

pub fn hala_visualization_2d_acceptance_sample_names() -> Vec<String> {
    hala_visualization_2d_acceptance_sample_names_filtered(false)
}

pub fn hala_visualization_2d_public_acceptance_sample_names() -> Vec<String> {
    hala_visualization_2d_acceptance_sample_names_filtered(true)
}

pub fn hala_visualization_2d_acceptance_sample(name: &str) -> Option<String> {
    visualization_2d_foundation_packet()
        .acceptance_samples
        .iter()
        .find(|sample| sample.sample_id == name)
        .map(hala_visualization_2d_acceptance_sample_json)
}

fn hala_visualization_2d_workflow_bundle_names_filtered(public_only: bool) -> Vec<String> {
    hala_visualization_2d_acceptance_sample_names_filtered(public_only)
}

pub fn hala_visualization_2d_workflow_bundle_names() -> Vec<String> {
    hala_visualization_2d_workflow_bundle_names_filtered(false)
}

pub fn hala_visualization_2d_public_workflow_bundle_names() -> Vec<String> {
    hala_visualization_2d_workflow_bundle_names_filtered(true)
}

pub fn hala_visualization_2d_workflow_bundle_json(name: &str) -> io::Result<Option<String>> {
    let packet = visualization_2d_foundation_packet();
    let Some(sample) = packet
        .acceptance_samples
        .iter()
        .find(|sample| sample.sample_id == name)
    else {
        return Ok(None);
    };
    let Some(contract) = packet
        .workflows
        .iter()
        .find(|contract| contract.workflow_id == sample.workflow_id)
    else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };

    let formal_objects = hala_visualization_2d_formal_objects()?;
    let formal_objects_json = hala_visualization_2d_formal_objects_json(&formal_objects);
    let asset_manifest_json = hala_visualization_2d_asset_manifest_json();
    let sample_json = hala_visualization_2d_acceptance_sample_json(sample);
    let workflow_json = hala_visualization_2d_workflow_contract_json(contract);
    let bridge_plan_json = hala_visualization_2d_bridge_plan_json(&packet.bridge_plan);
    let foundation_packet_json = hala_visualization_2d_foundation_packet_json()?;
    let integration_targets_json =
        hala_visualization_2d_json_string_array(packet.integration_targets);
    let template_assets_json = hala_visualization_2d_template_assets_json(packet.template_assets);
    let stage_deliverables_json =
        hala_visualization_2d_stage_deliverables_json(packet.stage_deliverables);
    let mut json = String::new();

    let _ = write!(
        &mut json,
        concat!(
            "{{\n",
            "  \"sample_id\": \"{}\",\n",
            "  \"scenario\": \"{}\",\n",
            "  \"workflow_contract\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"bridge_plan\": {},\n",
            "  \"workspace_templates\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"acceptance_gates\": {},\n",
            "  \"acceptance_sample\": {},\n",
            "  \"capability_commitments\": {},\n",
            "  \"backflow_contract\": {},\n",
            "  \"relationship_contracts\": {},\n",
            "  \"diagnostic_contracts\": {},\n",
            "  \"performance_baseline\": {},\n",
            "  \"foundation_manifest\": {},\n",
            "  \"foundation_packet\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"formal_objects\": {}\n",
            "}}"
        ),
        hala_visualization_2d_json_escape(sample.sample_id),
        hala_visualization_2d_json_escape(sample.scenario),
        workflow_json,
        integration_targets_json,
        bridge_plan_json,
        VISUALIZATION_2D_WORKSPACE_TEMPLATES_JSON,
        template_assets_json,
        stage_deliverables_json,
        VISUALIZATION_2D_ACCEPTANCE_GATES_JSON,
        sample_json,
        VISUALIZATION_2D_CAPABILITY_COMMITMENTS_JSON,
        VISUALIZATION_2D_BACKFLOW_CONTRACT_JSON,
        VISUALIZATION_2D_RELATIONSHIP_CONTRACTS_JSON,
        VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS_JSON,
        VISUALIZATION_2D_PERFORMANCE_BASELINE_JSON,
        VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON,
        foundation_packet_json,
        asset_manifest_json,
        formal_objects_json,
    );

    Ok(Some(json))
}

fn hala_visualization_2d_workflow_bundles_filtered(
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let mut bundles = BTreeMap::new();

    for workflow_name in hala_visualization_2d_workflow_bundle_names_filtered(public_only) {
        if let Some(bundle) = hala_visualization_2d_workflow_bundle_json(&workflow_name)? {
            bundles.insert(workflow_name, bundle);
        }
    }

    Ok(bundles)
}

pub fn hala_visualization_2d_workflow_bundles() -> io::Result<BTreeMap<String, String>> {
    hala_visualization_2d_workflow_bundles_filtered(false)
}

pub fn hala_visualization_2d_public_workflow_bundles() -> io::Result<BTreeMap<String, String>> {
    hala_visualization_2d_workflow_bundles_filtered(true)
}

pub fn hala_visualization_2d_result_object_package_json(name: &str) -> io::Result<Option<String>> {
    let Some(sample) = hala_visualization_2d_find_sample(name) else {
        return Ok(None);
    };
    let Some(workflow) = hala_visualization_2d_find_workflow(sample.workflow_id) else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };
    let package = hala_visualization_2d_sample_package(sample, workflow)?;
    Ok(Some(
        hala_visualization_2d_result_object_package_json_from_package(&package),
    ))
}

pub fn hala_visualization_2d_scene_cache_package_json(name: &str) -> io::Result<Option<String>> {
    let Some(sample) = hala_visualization_2d_find_sample(name) else {
        return Ok(None);
    };
    let Some(workflow) = hala_visualization_2d_find_workflow(sample.workflow_id) else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };
    let package = hala_visualization_2d_sample_package(sample, workflow)?;
    Ok(Some(
        hala_visualization_2d_scene_cache_package_json_from_package(&package),
    ))
}

pub fn hala_visualization_2d_acceptance_report_json(name: &str) -> io::Result<Option<String>> {
    let Some(sample) = hala_visualization_2d_find_sample(name) else {
        return Ok(None);
    };
    let Some(workflow) = hala_visualization_2d_find_workflow(sample.workflow_id) else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };
    let package = hala_visualization_2d_sample_package(sample, workflow)?;
    Ok(Some(
        hala_visualization_2d_acceptance_report_json_from_package(&package),
    ))
}

pub fn hala_visualization_2d_preview_svg(name: &str) -> io::Result<Option<String>> {
    let Some(sample) = hala_visualization_2d_find_sample(name) else {
        return Ok(None);
    };
    let Some(workflow) = hala_visualization_2d_find_workflow(sample.workflow_id) else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };
    let package = hala_visualization_2d_sample_package(sample, workflow)?;
    Ok(Some(hala_visualization_2d_preview_svg_from_package(
        &package,
    )))
}

fn hala_visualization_2d_workspace_formal_object_template_ref<'a>(
    templates: &'a VisualizationWorkspaceTemplates,
    object_id: &str,
) -> Option<&'a VisualizationWorkspaceFormalObjectTemplate> {
    templates
        .formal_object_templates
        .iter()
        .find(|template| template.object_id == object_id)
}

fn hala_visualization_2d_workspace_package_template_ref<'a>(
    templates: &'a VisualizationWorkspaceTemplates,
    template_id: &str,
) -> Option<&'a VisualizationWorkspacePackageTemplate> {
    templates
        .package_templates
        .iter()
        .find(|template| template.template_id == template_id)
}

fn hala_visualization_2d_required_field_gaps(
    payload_json: &str,
    required_fields: &[String],
) -> Vec<String> {
    required_fields
        .iter()
        .filter(|field| hala_visualization_2d_extract_named_value(payload_json, field).is_none())
        .cloned()
        .collect()
}

fn hala_visualization_2d_template_contract_gaps<T: AsRef<str>, U: AsRef<str>>(
    actual_values: &[T],
    expected_values: &[U],
) -> Vec<String> {
    let actual = actual_values
        .iter()
        .map(|value| value.as_ref().to_string())
        .collect::<BTreeSet<_>>();
    expected_values
        .iter()
        .filter_map(|value| {
            let owned = value.as_ref().to_string();
            if actual.contains(&owned) {
                None
            } else {
                Some(owned)
            }
        })
        .collect()
}

pub fn hala_visualization_2d_template_validation_report(
    package: &Visualization2DResultObjectPackage,
    scene_cache_package: Option<&Visualization2DSceneCachePackage>,
) -> VisualizationTemplateValidationReport {
    let templates = hala_visualization_2d_workspace_templates();
    let workspace_entry = typed_visualization_2d_workspace_entry(false);
    let expected_workspace_targets = workspace_entry
        .integration_targets
        .iter()
        .map(|item| (*item).to_string())
        .collect::<Vec<_>>();
    let mut validated_template_ids = Vec::new();
    let mut missing_fields = BTreeMap::new();
    let mut contract_mismatches = BTreeMap::new();

    if let Some(template) =
        hala_visualization_2d_workspace_formal_object_template_ref(&templates, "chart_object")
    {
        let payload_json = hala_visualization_2d_chart_object_json_typed(&package.chart_object);
        let field_gaps =
            hala_visualization_2d_required_field_gaps(&payload_json, &template.required_fields);
        validated_template_ids.push(template.template_id.clone());
        if !field_gaps.is_empty() {
            missing_fields.insert("chart_object".to_string(), field_gaps);
        }
        if package.chart_object.schema_version != template.schema_version {
            contract_mismatches.insert(
                "chart_object.schema_version".to_string(),
                vec![
                    format!("expected={}", template.schema_version),
                    format!("actual={}", package.chart_object.schema_version),
                ],
            );
        }
        let integration_gaps = hala_visualization_2d_template_contract_gaps(
            &package.chart_object.integration_targets,
            &template.integration_targets,
        );
        if !integration_gaps.is_empty() {
            contract_mismatches.insert(
                "chart_object.integration_targets".to_string(),
                integration_gaps,
            );
        }
        let alignment_gaps = hala_visualization_2d_template_contract_gaps(
            &package.chart_object.shared_runtime_alignment,
            &template.runtime_alignment,
        );
        if !alignment_gaps.is_empty() {
            contract_mismatches.insert(
                "chart_object.shared_runtime_alignment".to_string(),
                alignment_gaps,
            );
        }
        let diagnostic_tag_gaps = hala_visualization_2d_template_contract_gaps(
            &package.chart_object.diagnostic_tags,
            &template.diagnostic_tags,
        );
        if !diagnostic_tag_gaps.is_empty() {
            contract_mismatches.insert(
                "chart_object.diagnostic_tags".to_string(),
                diagnostic_tag_gaps,
            );
        }
    }

    if let Some(template) =
        hala_visualization_2d_workspace_formal_object_template_ref(&templates, "axis_config_table")
    {
        let payload_json =
            hala_visualization_2d_axis_config_table_json_typed(&package.axis_config_table);
        let field_gaps =
            hala_visualization_2d_required_field_gaps(&payload_json, &template.required_fields);
        validated_template_ids.push(template.template_id.clone());
        if !field_gaps.is_empty() {
            missing_fields.insert("axis_config_table".to_string(), field_gaps);
        }
        if package.axis_config_table.schema_version != template.schema_version {
            contract_mismatches.insert(
                "axis_config_table.schema_version".to_string(),
                vec![
                    format!("expected={}", template.schema_version),
                    format!("actual={}", package.axis_config_table.schema_version),
                ],
            );
        }
    }

    if let Some(template) = hala_visualization_2d_workspace_formal_object_template_ref(
        &templates,
        "series_style_archive",
    ) {
        let payload_json = hala_visualization_2d_style_archive_json_typed(&package.style_archive);
        let field_gaps =
            hala_visualization_2d_required_field_gaps(&payload_json, &template.required_fields);
        validated_template_ids.push(template.template_id.clone());
        if !field_gaps.is_empty() {
            missing_fields.insert("series_style_archive".to_string(), field_gaps);
        }
        if package.style_archive.schema_version != template.schema_version {
            contract_mismatches.insert(
                "series_style_archive.schema_version".to_string(),
                vec![
                    format!("expected={}", template.schema_version),
                    format!("actual={}", package.style_archive.schema_version),
                ],
            );
        }
        let mut entry_field_gaps = Vec::new();
        for (index, entry) in package.style_archive.entries.iter().enumerate() {
            for field_name in hala_visualization_2d_required_field_gaps(
                &hala_visualization_2d_style_entry_json_typed(entry),
                &template.entry_fields,
            ) {
                entry_field_gaps.push(format!("{index}.{field_name}"));
            }
        }
        if !entry_field_gaps.is_empty() {
            missing_fields.insert("series_style_archive.entries".to_string(), entry_field_gaps);
        }
    }

    if let Some(template) = hala_visualization_2d_workspace_formal_object_template_ref(
        &templates,
        "result_description_card",
    ) {
        let payload_json =
            hala_visualization_2d_result_description_card_json_typed(&package.description_card);
        let field_gaps =
            hala_visualization_2d_required_field_gaps(&payload_json, &template.required_fields);
        validated_template_ids.push(template.template_id.clone());
        if !field_gaps.is_empty() {
            missing_fields.insert("result_description_card".to_string(), field_gaps);
        }
        if package.description_card.schema_version != template.schema_version {
            contract_mismatches.insert(
                "result_description_card.schema_version".to_string(),
                vec![
                    format!("expected={}", template.schema_version),
                    format!("actual={}", package.description_card.schema_version),
                ],
            );
        }
    }

    if let Some(template) = hala_visualization_2d_workspace_package_template_ref(
        &templates,
        "template.result_object_package.entry",
    ) {
        validated_template_ids.push(template.template_id.clone());
        let required_object_gaps = template
            .required_objects
            .iter()
            .filter_map(|object_id| match object_id.as_str() {
                "chart_object"
                | "axis_config_table"
                | "series_style_archive"
                | "result_description_card" => None,
                _ => Some(object_id.clone()),
            })
            .collect::<Vec<_>>();
        if !required_object_gaps.is_empty() {
            missing_fields.insert(
                "result_object_package.required_objects".to_string(),
                required_object_gaps,
            );
        }
        if package.schema_version != HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION {
            contract_mismatches.insert(
                "result_object_package.schema_version".to_string(),
                vec![
                    format!("expected={HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION}"),
                    format!("actual={}", package.schema_version),
                ],
            );
        }
        if let Some(expected_record_kind) = template.workspace_record_kind.as_ref() {
            let actual_record_kind = "visualization_2d_result_object_package".to_string();
            if actual_record_kind != *expected_record_kind {
                contract_mismatches.insert(
                    "result_object_package.workspace_record_kind".to_string(),
                    vec![
                        format!("expected={expected_record_kind}"),
                        format!("actual={actual_record_kind}"),
                    ],
                );
            }
        }
    }

    let workspace_target_gaps = hala_visualization_2d_template_contract_gaps(
        &package.workspace_targets,
        &expected_workspace_targets,
    );
    if !workspace_target_gaps.is_empty() {
        contract_mismatches.insert(
            "result_object_package.workspace_targets".to_string(),
            workspace_target_gaps,
        );
    }

    if let Some(scene_cache_package) = scene_cache_package {
        if let Some(template) = hala_visualization_2d_workspace_package_template_ref(
            &templates,
            "template.scene_cache_package.entry",
        ) {
            let payload_json =
                hala_visualization_2d_scene_cache_package_json_typed(scene_cache_package);
            let field_gaps =
                hala_visualization_2d_required_field_gaps(&payload_json, &template.required_fields);
            validated_template_ids.push(template.template_id.clone());
            if !field_gaps.is_empty() {
                missing_fields.insert("scene_cache_package".to_string(), field_gaps);
            }
            if scene_cache_package.schema_version != HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION {
                contract_mismatches.insert(
                    "scene_cache_package.schema_version".to_string(),
                    vec![
                        format!("expected={HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION}"),
                        format!("actual={}", scene_cache_package.schema_version),
                    ],
                );
            }
            if let Some(expected_record_kind) = template.workspace_record_kind.as_ref() {
                let actual_record_kind = "visualization_2d_scene_cache_package".to_string();
                if actual_record_kind != *expected_record_kind {
                    contract_mismatches.insert(
                        "scene_cache_package.workspace_record_kind".to_string(),
                        vec![
                            format!("expected={expected_record_kind}"),
                            format!("actual={actual_record_kind}"),
                        ],
                    );
                }
            }
        }

        if scene_cache_package.chart_id != package.chart_object.chart_id {
            contract_mismatches.insert(
                "scene_cache_package.chart_id".to_string(),
                vec![
                    format!("expected={}", package.chart_object.chart_id),
                    format!("actual={}", scene_cache_package.chart_id),
                ],
            );
        }
        let scene_cache_target_gaps = hala_visualization_2d_template_contract_gaps(
            &scene_cache_package.integration_targets,
            &expected_workspace_targets,
        );
        if !scene_cache_target_gaps.is_empty() {
            contract_mismatches.insert(
                "scene_cache_package.integration_targets".to_string(),
                scene_cache_target_gaps,
            );
        }
    }

    let missing_field_groups = missing_fields.keys().cloned().collect::<Vec<_>>();
    let contract_mismatch_groups = contract_mismatches.keys().cloned().collect::<Vec<_>>();
    let passed = missing_fields.is_empty() && contract_mismatches.is_empty();
    let diagnostics = vec![Visualization2DDiagnosticRecord {
        code: if passed {
            "HALA_VIS2D_TEMPLATE_VALIDATION_PASSED".to_string()
        } else {
            "HALA_VIS2D_TEMPLATE_VALIDATION_FAILED".to_string()
        },
        severity: if passed {
            "info".to_string()
        } else {
            "error".to_string()
        },
        message: if passed {
            "visualization 2d workspace templates match the archived package surface".to_string()
        } else {
            "visualization 2d workspace templates drifted from the archived package surface"
                .to_string()
        },
        context: BTreeMap::from([
            ("package_id".to_string(), package.package_id.clone()),
            (
                "validated_template_ids".to_string(),
                validated_template_ids.join("|"),
            ),
            (
                "missing_field_groups".to_string(),
                missing_field_groups.join("|"),
            ),
            (
                "contract_mismatch_groups".to_string(),
                contract_mismatch_groups.join("|"),
            ),
        ]),
    }];

    VisualizationTemplateValidationReport {
        package_id: package.package_id.clone(),
        template_asset: "assets/visualization_2d_workspace_templates.json".to_string(),
        validated_template_ids,
        missing_fields,
        contract_mismatches,
        passed,
        diagnostics,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG.to_string(),
        asset_path: "validation/visualization_2d_template_validation_report".to_string(),
    }
}

pub fn hala_visualization_2d_archive_result_object_package<P: AsRef<Path>>(
    root: P,
    package: &Visualization2DResultObjectPackage,
    scene_cache_package: Option<&Visualization2DSceneCachePackage>,
    acceptance_report: Option<&Visualization2DAcceptanceReport>,
) -> io::Result<BTreeMap<String, String>> {
    let template_validation_report =
        hala_visualization_2d_template_validation_report(package, scene_cache_package);
    if !template_validation_report.passed {
        let missing_groups = template_validation_report
            .missing_fields
            .keys()
            .cloned()
            .collect::<Vec<_>>()
            .join(", ");
        let mismatch_groups = template_validation_report
            .contract_mismatches
            .keys()
            .cloned()
            .collect::<Vec<_>>()
            .join(", ");
        let mut details = Vec::new();
        if !missing_groups.is_empty() {
            details.push(format!("missing fields: {missing_groups}"));
        }
        if !mismatch_groups.is_empty() {
            details.push(format!("contract mismatches: {mismatch_groups}"));
        }
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            format!(
                "visualization result object package does not satisfy the frozen workspace templates{}",
                if details.is_empty() {
                    String::new()
                } else {
                    format!(" ({})", details.join("; "))
                }
            ),
        ));
    }
    if package.package_id.trim().is_empty() || package.chart_object.chart_id.trim().is_empty() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "visualization result object package requires non-empty package and chart identifiers",
        ));
    }
    if let Some(scene_cache_package) = scene_cache_package {
        if scene_cache_package.chart_id.trim().is_empty()
            || scene_cache_package.chart_id != package.chart_object.chart_id
        {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "visualization scene cache package must reference the archived chart object",
            ));
        }
    }
    if let Some(acceptance_report) = acceptance_report {
        if acceptance_report.package_id.trim().is_empty()
            || acceptance_report.package_id != package.package_id
        {
            return Err(io::Error::new(
                io::ErrorKind::InvalidInput,
                "visualization acceptance report must reference the archived result object package",
            ));
        }
    }

    let root = root.as_ref();
    let result_root = root.join("visualization_result_object_pack");
    let scene_root = root.join("render_scene_cache_pack");
    let gallery_root = root.join("visual_regression_gallery");
    let validation_root = root.join("validation");
    let mut written = BTreeMap::new();

    fs::create_dir_all(&result_root)?;
    fs::create_dir_all(&scene_root)?;
    fs::create_dir_all(&gallery_root)?;
    fs::create_dir_all(&validation_root)?;

    let files = [
        (
            "chart_object",
            result_root.join("chart_object.json"),
            hala_visualization_2d_chart_object_json_typed(&package.chart_object),
        ),
        (
            "result_description_card",
            result_root.join("result_description_card.json"),
            hala_visualization_2d_result_description_card_json_typed(&package.description_card),
        ),
        (
            "plot_result_package",
            result_root.join("plot_result_package.json"),
            hala_visualization_2d_result_object_package_json_typed(package),
        ),
        (
            "axis_config_table",
            scene_root.join("axis_config_table.json"),
            hala_visualization_2d_axis_config_table_json_typed(&package.axis_config_table),
        ),
        (
            "series_style_archive",
            scene_root.join("series_style_archive.json"),
            hala_visualization_2d_style_archive_json_typed(&package.style_archive),
        ),
        (
            "template_validation_report",
            validation_root.join("template_validation_report.json"),
            hala_visualization_2d_template_validation_report_json(&template_validation_report),
        ),
    ];

    for (key, path, payload) in files {
        fs::write(&path, payload)?;
        written.insert(key.to_string(), path.display().to_string());
    }

    if let Some(scene_cache_package) = scene_cache_package {
        let scene_cache_path = scene_root.join("plot_scene_cache.json");
        fs::write(
            &scene_cache_path,
            hala_visualization_2d_scene_cache_package_json_typed(scene_cache_package),
        )?;
        written.insert(
            "plot_scene_cache".to_string(),
            scene_cache_path.display().to_string(),
        );
    }

    if let Some(acceptance_report) = acceptance_report {
        let acceptance_report_path = gallery_root.join("acceptance_report.json");
        fs::write(
            &acceptance_report_path,
            hala_visualization_2d_acceptance_report_json_typed(acceptance_report),
        )?;
        written.insert(
            "acceptance_report".to_string(),
            acceptance_report_path.display().to_string(),
        );
    }

    let preview_path = gallery_root.join("plot_preview.svg");
    fs::write(
        &preview_path,
        hala_visualization_2d_preview_svg_from_result_object_package(package),
    )?;
    written.insert(
        "plot_preview_svg".to_string(),
        preview_path.display().to_string(),
    );

    let gallery_entry_path = gallery_root.join("gallery_entry.json");
    fs::write(
        &gallery_entry_path,
        hala_visualization_2d_gallery_entry_json_typed(package, acceptance_report.is_some()),
    )?;
    written.insert(
        "gallery_entry".to_string(),
        gallery_entry_path.display().to_string(),
    );

    Ok(written)
}

pub fn hala_visualization_2d_archive_acceptance_sample<P: AsRef<Path>>(
    root: P,
    name: &str,
) -> io::Result<Option<BTreeMap<String, String>>> {
    let Some(sample) = hala_visualization_2d_find_sample(name) else {
        return Ok(None);
    };
    let Some(workflow) = hala_visualization_2d_find_workflow(sample.workflow_id) else {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            "visualization acceptance sample missing workflow contract",
        ));
    };
    let package = hala_visualization_2d_sample_package(sample, workflow)?;
    let chart_object_json = hala_visualization_2d_chart_object_json(&package);
    let result_description_card_json = hala_visualization_2d_result_description_card_json(&package);
    let result_object_package_json =
        hala_visualization_2d_result_object_package_json_from_package(&package);
    let axis_config_table_json = hala_visualization_2d_axis_config_table_json(&package);
    let style_archive_json = hala_visualization_2d_style_archive_json(&package);
    let scene_cache_json = hala_visualization_2d_scene_cache_package_json_from_package(&package);
    let acceptance_report_json =
        hala_visualization_2d_acceptance_report_json_from_package(&package);
    let preview_svg = hala_visualization_2d_preview_svg_from_package(&package);
    let typed_package =
        typed_visualization_2d_acceptance_sample_package(name).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization acceptance sample missing typed result object package",
            )
        })?;
    let typed_scene_cache_package = typed_visualization_2d_scene_cache_package(
        &format!("{}_scene_cache", typed_package.package_id),
        &typed_package,
        sample.render_strategy_id,
        0,
    );
    let template_validation_report = hala_visualization_2d_template_validation_report(
        &typed_package,
        Some(&typed_scene_cache_package),
    );
    let workflow_bundle_json =
        hala_visualization_2d_workflow_bundle_json(name)?.ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization acceptance sample missing workflow bundle",
            )
        })?;
    let sample_pack_json =
        hala_visualization_2d_regression_sample_pack_json(name)?.ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization acceptance sample missing regression sample pack",
            )
        })?;

    let root = root.as_ref().join(name);
    let result_root = root.join("visualization_result_object_pack");
    let scene_root = root.join("render_scene_cache_pack");
    let gallery_root = root.join("visual_regression_gallery");
    let validation_root = root.join("validation");
    let archive_manifest_json = hala_visualization_2d_archive_manifest_json(sample.sample_id);
    let mut written = BTreeMap::new();

    fs::create_dir_all(&result_root)?;
    fs::create_dir_all(&scene_root)?;
    fs::create_dir_all(&gallery_root)?;
    fs::create_dir_all(&validation_root)?;

    let files = [
        (
            "chart_object",
            result_root.join("chart_object.json"),
            chart_object_json,
        ),
        (
            "result_description_card",
            result_root.join("result_description_card.json"),
            result_description_card_json,
        ),
        (
            "plot_result_package",
            result_root.join("plot_result_package.json"),
            result_object_package_json,
        ),
        (
            "workflow_bundle",
            result_root.join("workflow_bundle.json"),
            workflow_bundle_json,
        ),
        (
            "axis_config_table",
            scene_root.join("axis_config_table.json"),
            axis_config_table_json,
        ),
        (
            "series_style_archive",
            scene_root.join("series_style_archive.json"),
            style_archive_json,
        ),
        (
            "plot_scene_cache",
            scene_root.join("plot_scene_cache.json"),
            scene_cache_json,
        ),
        (
            "acceptance_report",
            gallery_root.join("acceptance_report.json"),
            acceptance_report_json,
        ),
        (
            "template_validation_report",
            validation_root.join("template_validation_report.json"),
            hala_visualization_2d_template_validation_report_json(&template_validation_report),
        ),
        (
            "gallery_entry",
            gallery_root.join("gallery_entry.json"),
            hala_visualization_2d_gallery_entry_json(&package),
        ),
        (
            "sample_manifest",
            gallery_root.join("sample_manifest.json"),
            hala_visualization_2d_sample_manifest_json(sample),
        ),
        (
            "regression_sample_pack",
            gallery_root.join("regression_sample_pack.json"),
            sample_pack_json,
        ),
        (
            "archive_manifest",
            root.join("archive_manifest.json"),
            archive_manifest_json,
        ),
    ];

    for (key, path, payload) in files {
        fs::write(&path, payload)?;
        written.insert(key.to_string(), path.display().to_string());
    }

    let preview_path = gallery_root.join("plot_preview.svg");
    fs::write(&preview_path, preview_svg)?;
    written.insert(
        "plot_preview_svg".to_string(),
        preview_path.display().to_string(),
    );

    Ok(Some(written))
}

pub fn hala_visualization_2d_archive_acceptance_samples<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, BTreeMap<String, String>>> {
    hala_visualization_2d_archive_acceptance_samples_filtered(root, false)
}

pub fn hala_visualization_2d_archive_acceptance_samples_filtered<P: AsRef<Path>>(
    root: P,
    public_only: bool,
) -> io::Result<BTreeMap<String, BTreeMap<String, String>>> {
    let mut archived = BTreeMap::new();
    for name in hala_visualization_2d_workflow_bundle_names_filtered(public_only) {
        if let Some(sample_archive) = hala_visualization_2d_archive_acceptance_sample(&root, &name)?
        {
            archived.insert(name, sample_archive);
        }
    }
    Ok(archived)
}

pub fn hala_visualization_2d_archive_public_acceptance_samples<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, BTreeMap<String, String>>> {
    hala_visualization_2d_archive_acceptance_samples_filtered(root, true)
}

pub fn hala_visualization_2d_archive_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for name in hala_visualization_2d_asset_names() {
        if let (Some(file), Some(text)) = (
            hala_visualization_2d_asset_file(name),
            hala_visualization_2d_asset(name),
        ) {
            let path = root.join(file);
            fs::write(&path, text)?;
            written.insert((*name).to_string(), path.display().to_string());
        }
    }

    let manifest_path = root.join("asset_manifest.json");
    fs::write(&manifest_path, hala_visualization_2d_asset_manifest_json())?;
    written.insert(
        "asset_manifest".to_string(),
        manifest_path.display().to_string(),
    );

    Ok(written)
}

pub fn hala_visualization_2d_archive_workspace<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    hala_visualization_2d_archive_workspace_filtered(root, false)
}

pub fn hala_visualization_2d_archive_foundation<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for (name, path) in hala_visualization_2d_archive_assets(root.join("assets"))? {
        written.insert(format!("asset:{name}"), path);
    }

    for (filename, payload, key) in hala_visualization_2d_foundation_archive_metadata_payloads()? {
        let target = root.join(filename);
        fs::write(&target, payload)?;
        written.insert(key.to_string(), target.display().to_string());
    }

    let archive_manifest_path = root.join("archive_manifest.json");
    fs::write(
        &archive_manifest_path,
        hala_visualization_2d_foundation_archive_manifest_json(&written, root)?,
    )?;
    written.insert(
        "archive_manifest".to_string(),
        archive_manifest_path.display().to_string(),
    );

    Ok(written)
}

pub fn hala_visualization_2d_archive_workspace_filtered<P: AsRef<Path>>(
    root: P,
    public_only: bool,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    let formal_objects = hala_visualization_2d_formal_objects()?;
    let asset_manifest_json = hala_visualization_2d_asset_manifest_json();
    let formal_objects_json = hala_visualization_2d_formal_objects_json(&formal_objects);
    let foundation_packet_json = hala_visualization_2d_foundation_packet_json()?;
    let foundation_readiness_json = hala_visualization_2d_foundation_readiness_json();
    let phase_progression_json = hala_visualization_2d_phase_progression_json();
    let first_usable_readiness_json = hala_visualization_2d_first_usable_readiness_report_json();
    let foundation_asset_validation_summary_json =
        hala_visualization_2d_foundation_asset_validation_summary_json(
            &hala_visualization_2d_foundation_asset_validation_summary(),
        );
    let frozen_asset_alignment_report_json =
        hala_visualization_2d_frozen_asset_alignment_report_json(
            &hala_visualization_2d_frozen_asset_alignment_report(),
        );
    let stage_deliverables_json = hala_visualization_2d_stage_deliverables_json(
        visualization_2d_foundation_packet().stage_deliverables,
    );
    let template_assets_json = hala_visualization_2d_template_assets_json(
        visualization_2d_foundation_packet().template_assets,
    );
    let workflow_names = hala_visualization_2d_workflow_bundle_names_filtered(public_only);
    let workspace_surface_sample_name =
        hala_visualization_2d_workspace_surface_sample_name(&workflow_names).map(str::to_string);
    let workspace_entry_json =
        hala_visualization_2d_workspace_entry_json(public_only, &workflow_names);
    let workspace_records_json = hala_visualization_2d_workspace_records_json(
        &workflow_names,
        workspace_surface_sample_name.as_deref(),
    );
    let bundle_root = root.join("workflow_bundles");
    let sample_pack_root = root.join("sample_packs");

    fs::create_dir_all(root)?;
    for (name, path) in hala_visualization_2d_archive_assets(root.join("assets"))? {
        written.insert(format!("asset:{name}"), path);
    }

    if let Some(sample_id) = workspace_surface_sample_name.as_deref() {
        let sample = typed_visualization_2d_acceptance_sample(sample_id).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "visualization workspace archive missing default workspace sample",
            )
        })?;
        let package =
            typed_visualization_2d_acceptance_sample_package(sample_id).ok_or_else(|| {
                io::Error::new(
                    io::ErrorKind::InvalidData,
                    "visualization workspace archive missing default workspace package",
                )
            })?;
        let scene_cache_package = typed_visualization_2d_scene_cache_package(
            &format!("{}_scene_cache", package.package_id),
            &package,
            sample.render_strategy_id,
            0,
        );
        let acceptance_report = typed_visualization_2d_acceptance_report(
            &package,
            sample.peak_render_time_ms,
            sample.regression_pass_rate,
        );

        for (key, path) in hala_visualization_2d_archive_result_object_package(
            root,
            &package,
            Some(&scene_cache_package),
            Some(&acceptance_report),
        )? {
            written.insert(format!("workspace_surface:{key}"), path);
        }
    }

    let root_payloads = [
        ("asset_manifest.json", asset_manifest_json, "asset_manifest"),
        ("formal_objects.json", formal_objects_json, "formal_objects"),
        (
            "foundation_manifest.json",
            VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST_JSON.to_string(),
            "foundation_manifest",
        ),
        (
            "foundation_packet.json",
            foundation_packet_json,
            "foundation_packet",
        ),
        (
            "foundation_readiness.json",
            foundation_readiness_json,
            "foundation_readiness",
        ),
        (
            "phase_progression.json",
            phase_progression_json,
            "phase_progression",
        ),
        (
            "first_usable_readiness_report.json",
            first_usable_readiness_json,
            "first_usable_readiness_report",
        ),
        (
            "foundation_asset_validation_summary.json",
            foundation_asset_validation_summary_json,
            "foundation_asset_validation_summary",
        ),
        (
            "frozen_asset_alignment_report.json",
            frozen_asset_alignment_report_json,
            "frozen_asset_alignment_report",
        ),
        (
            "stage_deliverables.json",
            stage_deliverables_json,
            "stage_deliverables",
        ),
        (
            "template_assets.json",
            template_assets_json,
            "template_assets",
        ),
        (
            "workspace_entry.json",
            workspace_entry_json,
            "workspace_entry",
        ),
        (
            "workspace_records.json",
            workspace_records_json,
            "workspace_records",
        ),
    ];

    for (filename, payload, key) in root_payloads {
        let target = root.join(filename);
        fs::write(&target, payload)?;
        written.insert(key.to_string(), target.display().to_string());
    }

    fs::create_dir_all(&bundle_root)?;
    for (name, bundle_json) in hala_visualization_2d_workflow_bundles_filtered(public_only)? {
        let bundle_path = bundle_root.join(format!("{name}.json"));
        fs::write(&bundle_path, bundle_json)?;
        written.insert(
            format!("workflow_bundle:{name}"),
            bundle_path.display().to_string(),
        );
    }

    fs::create_dir_all(&sample_pack_root)?;
    for (name, sample_pack_json) in
        hala_visualization_2d_regression_sample_packs_filtered(public_only)?
    {
        let sample_pack_path = sample_pack_root.join(format!("{name}.json"));
        fs::write(&sample_pack_path, sample_pack_json)?;
        written.insert(
            format!("sample_pack:{name}"),
            sample_pack_path.display().to_string(),
        );
        if let Some(sample_archive) =
            hala_visualization_2d_archive_acceptance_sample(root.join("samples"), &name)?
        {
            for (key, path) in sample_archive {
                written.insert(format!("sample:{name}:{key}"), path);
            }
        }
    }

    Ok(written)
}

pub fn hala_visualization_2d_archive_public_workspace<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    hala_visualization_2d_archive_workspace_filtered(root, true)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::env;
    use std::path::{Path, PathBuf};
    use std::time::{SystemTime, UNIX_EPOCH};

    fn hala_visualization_2d_test_dir(label: &str) -> PathBuf {
        let stamp = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system clock must be monotonic for tests")
            .as_nanos();
        env::temp_dir().join(format!("hala_visualization_2d_{label}_{stamp}"))
    }

    #[test]
    fn public_sample_names_exclude_internal_validation_samples() {
        let public_names = hala_visualization_2d_public_acceptance_sample_names();
        let expected = HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
            .iter()
            .map(|sample_id| (*sample_id).to_string())
            .collect::<Vec<_>>();

        assert_eq!(public_names, expected);
        assert!(hala_visualization_2d_acceptance_sample_names().len() > public_names.len());
    }

    #[test]
    fn archive_public_acceptance_samples_skips_internal_validation_assets() {
        let root = hala_visualization_2d_test_dir("public_samples");
        let archived = hala_visualization_2d_archive_public_acceptance_samples(&root)
            .expect("public acceptance sample archive should succeed");

        assert_eq!(
            archived.len(),
            HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len()
        );
        assert!(!archived.contains_key("vis2d_regression_gallery_case"));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_public_workspace_filters_internal_validation_records() {
        let root = hala_visualization_2d_test_dir("public_workspace");
        let written = hala_visualization_2d_archive_public_workspace(&root)
            .expect("public workspace archive should succeed");
        let workspace_entry = std::fs::read_to_string(root.join("workspace_entry.json"))
            .expect("workspace entry should be written");
        let workspace_records = std::fs::read_to_string(root.join("workspace_records.json"))
            .expect("workspace records should be written");

        assert!(written.contains_key("workflow_bundle:vis2d_teaching_sample_case"));
        assert!(written.contains_key("workflow_bundle:vis3d_reproduction_slice_case"));
        assert!(written.contains_key("workspace_surface:plot_result_package"));
        assert!(written.contains_key("workspace_surface:plot_scene_cache"));
        assert!(written.contains_key("workspace_surface:template_validation_report"));
        assert!(written.contains_key("workspace_surface:plot_preview_svg"));
        assert!(!written
            .keys()
            .any(|key| key.contains("vis2d_regression_gallery_case")));
        assert!(workspace_entry.contains("\"public_only\": true"));
        assert!(!workspace_entry.contains("workflow_bundles/vis2d_regression_gallery_case.json"));
        assert!(!workspace_entry.contains("sample_packs/vis2d_regression_gallery_case.json"));
        assert!(root
            .join("visualization_result_object_pack")
            .join("plot_result_package.json")
            .is_file());
        assert!(root
            .join("render_scene_cache_pack")
            .join("plot_scene_cache.json")
            .is_file());
        assert!(root
            .join("visual_regression_gallery")
            .join("plot_preview.svg")
            .is_file());
        assert!(workspace_records.contains(
            "\"result_object_package\": {\"kind\": \"visualization_2d_result_object_package\""
        ));
        assert!(workspace_records.contains(
            "\"scene_cache_package\": {\"kind\": \"visualization_2d_scene_cache_package\""
        ));
        assert!(workspace_records.contains(
            "\"template_validation_report\": {\"kind\": \"visualization_2d_template_validation_report\""
        ));
        assert!(workspace_records
            .contains("\"preview_surface\": {\"kind\": \"visualization_2d_preview_surface\""));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn first_usable_readiness_report_tracks_pending_bridge_exit_ready_state_and_archive_outputs() {
        let root = hala_visualization_2d_test_dir("first_usable_workspace");
        let report = hala_visualization_2d_first_usable_readiness_report();
        let json = hala_visualization_2d_first_usable_readiness_report_json();
        let phase_progression_json = hala_visualization_2d_phase_progression_json();
        let written = hala_visualization_2d_archive_workspace(&root)
            .expect("workspace archive should include first-usable readiness outputs");
        let workspace_records = std::fs::read_to_string(root.join("workspace_records.json"))
            .expect("workspace records should be written");

        assert_eq!(report.target_stage, "first_usable_capability");
        assert_eq!(
            report.pending_promotion_capability_ids,
            vec!["external_bridge_exit_plan".to_string()]
        );
        assert_eq!(report.external_bridge_count, 0);
        assert_eq!(report.status, "ready");
        assert!(report.blocking_bridge_ids.is_empty());
        assert!(report.blocking_reasons.is_empty());
        assert!(json.contains("\"blocking_bridge_ids\": ["));
        assert!(json.contains("\"status\": \"ready\""));
        assert!(phase_progression_json.contains("\"stage\": \"first_usable_capability\""));
        assert!(written.contains_key("phase_progression"));
        assert!(written.contains_key("first_usable_readiness_report"));
        assert!(workspace_records
            .contains("\"phase_progression\": {\"kind\": \"visualization_2d_phase_progression\""));
        assert!(workspace_records.contains("\"first_usable_readiness_report\": {\"kind\": \"visualization_2d_first_usable_readiness_report\""));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn governance_assets_are_discoverable_in_public_manifest() {
        let asset_names = hala_visualization_2d_asset_names();
        let expected_assets = [
            "visualization_2d_capability_commitments",
            "visualization_2d_backflow_contract",
            "visualization_2d_relationship_contracts",
            "visualization_2d_diagnostic_contracts",
            "visualization_2d_external_bridge_plan",
            "visualization_2d_performance_baseline",
            "visualization_2d_foundation_freeze_manifest",
            "visualization_2d_workspace_templates",
        ];

        for asset_name in expected_assets {
            assert!(
                asset_names.contains(&asset_name),
                "asset registry should contain {asset_name}"
            );
            assert!(
                hala_visualization_2d_asset(asset_name).is_some(),
                "embedded asset payload should exist for {asset_name}"
            );
        }

        let manifest = hala_visualization_2d_asset_manifest();
        let manifest_names = manifest
            .iter()
            .map(|entry| entry.asset_name)
            .collect::<Vec<_>>();

        for asset_name in expected_assets {
            assert!(
                manifest_names.contains(&asset_name),
                "asset manifest should contain {asset_name}"
            );
        }
    }

    #[test]
    fn foundation_asset_validation_summary_passes_for_frozen_assets() {
        let summary = hala_visualization_2d_foundation_asset_validation_summary();

        assert!(summary.passed);
        assert_eq!(
            summary.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(summary.stage, "foundation_frozen");
        assert_eq!(
            summary.public_capability_ids,
            vec![
                "formal_chart_object".to_string(),
                "formal_axis_config_table".to_string(),
                "formal_series_style_archive".to_string(),
                "formal_result_description_card".to_string(),
                "result_object_package_entry".to_string(),
                "scene_cache_package_entry".to_string(),
                "visual_regression_gallery_entry".to_string(),
            ]
        );
        assert_eq!(
            summary.internal_validation_sample_ids,
            vec!["vis2d_regression_gallery_case".to_string()]
        );
        assert_eq!(
            summary.formal_object_ids,
            vec![
                "chart_object".to_string(),
                "axis_config_table".to_string(),
                "series_style_archive".to_string(),
                "result_description_card".to_string(),
            ]
        );
        assert_eq!(
            summary.whole_machine_route_ids,
            vec![
                "desktop_shell.workspace".to_string(),
                "task_scheduler".to_string(),
                "project_space".to_string(),
            ]
        );
        assert_eq!(summary.preview_surface_id, "native_svg_preview_surface");
        assert_eq!(
            summary.preview_surface_asset,
            "visual_regression_gallery/plot_preview.svg"
        );
        assert_eq!(
            summary.acceptance_gate_dimensions,
            vec![
                "functional_completeness".to_string(),
                "numerical_stability".to_string(),
                "performance_ceiling".to_string(),
            ]
        );
        assert!(summary.missing_assets.manifest_assets.is_empty());
        assert!(summary.checks.deliverable_categories_complete);
        assert!(summary.checks.bridge_governance_frozen);
        assert!(summary.checks.formal_objects_frozen);
        assert!(summary.checks.whole_machine_routes_frozen);
        assert!(summary.checks.preview_surface_routed);
    }

    #[test]
    fn frozen_asset_alignment_report_passes_for_current_assets() {
        let report = hala_visualization_2d_frozen_asset_alignment_report();

        assert!(report.passed);
        assert_eq!(report.version_tag, HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG);
        assert_eq!(report.checked_assets, hala_visualization_2d_asset_names());
        assert_eq!(report.aligned_assets, hala_visualization_2d_asset_names());
        assert!(report.missing_assets.is_empty());
        assert!(report.unexpected_assets.is_empty());
        assert!(report.drifted_assets.is_empty());
    }

    #[test]
    fn frozen_asset_alignment_report_detects_payload_and_shape_drift() {
        let mut assets = hala_visualization_2d_assets()
            .into_iter()
            .map(|(name, payload)| (name.to_string(), payload.to_string()))
            .collect::<BTreeMap<_, _>>();
        let gates_text = assets
            .get("visualization_2d_acceptance_gates")
            .cloned()
            .expect("acceptance gates asset should exist")
            .replacen("\"threshold\": 1.0", "\"threshold\": 0.5", 1);
        let bridge_text = assets
            .get("visualization_2d_external_bridge_plan")
            .cloned()
            .expect("external bridge plan asset should exist")
            .replacen("\"diagnostics\"", "\"retired_diagnostics\"", 1);

        assets.insert("visualization_2d_acceptance_gates".to_string(), gates_text);
        assets.insert(
            "visualization_2d_external_bridge_plan".to_string(),
            bridge_text,
        );

        let report = hala_visualization_2d_frozen_asset_alignment_report_from_assets(&assets);
        let drifted_assets = report
            .drifted_assets
            .iter()
            .map(|entry| entry.asset_name.as_str())
            .collect::<Vec<_>>();
        let bridge_drift = report
            .drifted_assets
            .iter()
            .find(|entry| entry.asset_name == "visualization_2d_external_bridge_plan")
            .expect("external bridge plan drift should be reported");

        assert!(!report.passed);
        assert!(report.missing_assets.is_empty());
        assert!(report.unexpected_assets.is_empty());
        assert!(drifted_assets.contains(&"visualization_2d_acceptance_gates"));
        assert!(drifted_assets.contains(&"visualization_2d_external_bridge_plan"));
        assert!(bridge_drift
            .missing_top_level_fields
            .iter()
            .any(|field| field == "diagnostics"));
    }

    #[test]
    fn foundation_asset_validation_summary_reports_broken_public_sample_closure() {
        let mut assets = hala_visualization_2d_assets()
            .into_iter()
            .map(|(name, payload)| (name.to_string(), payload.to_string()))
            .collect::<BTreeMap<_, _>>();
        let manifest_text = assets
            .get("visualization_2d_foundation_freeze_manifest")
            .cloned()
            .expect("freeze manifest asset should exist")
            .replace(
                "\"public_sample_ids\": [\n    \"vis2d_teaching_sample_case\",\n    \"vis3d_reproduction_slice_case\"\n  ]",
                "\"public_sample_ids\": [\n    \"vis2d_teaching_sample_case\"\n  ]",
            );
        let backflow_text = assets
            .get("visualization_2d_backflow_contract")
            .cloned()
            .expect("backflow contract asset should exist")
            .replacen(
                "\"supporting_assets\": [\n",
                "\"supporting_assets\": [\n    \"visualization_2d_missing_asset\",\n",
                1,
            );

        assets.insert(
            "visualization_2d_foundation_freeze_manifest".to_string(),
            manifest_text,
        );
        assets.insert(
            "visualization_2d_backflow_contract".to_string(),
            backflow_text,
        );

        let summary =
            hala_visualization_2d_foundation_asset_validation_summary_from_assets(&assets);

        assert!(!summary.passed);
        assert!(!summary.checks.public_samples_frozen);
        assert!(!summary.checks.supporting_assets_registered);
        assert_eq!(
            summary.missing_assets.supporting_assets,
            vec!["visualization_2d_missing_asset".to_string()]
        );
    }

    #[test]
    fn foundation_asset_validation_summary_reports_unfrozen_bridge_governance() {
        let mut assets = hala_visualization_2d_assets()
            .into_iter()
            .map(|(name, payload)| (name.to_string(), payload.to_string()))
            .collect::<BTreeMap<_, _>>();
        let bridge_text = assets
            .get("visualization_2d_external_bridge_plan")
            .cloned()
            .expect("external bridge plan asset should exist")
            .replace(
                "\"replacement_stage\": \"first_usable_capability\"",
                "\"replacement_stage\": \"foundation_frozen\"",
            )
            .replace(
                "\"exit_conditions\": [\n    \"formal_asset_archive_writer_covers_chart_axis_style_description_package\",\n    \"native_svg_preview_covers_public_samples_and_regression_gallery\",\n    \"workspace_preview_surface_replaces_optional_matplotlib_bridge\"\n  ]",
                "\"exit_conditions\": []",
            );

        assets.insert(
            "visualization_2d_external_bridge_plan".to_string(),
            bridge_text,
        );

        let summary =
            hala_visualization_2d_foundation_asset_validation_summary_from_assets(&assets);

        assert!(!summary.passed);
        assert!(!summary.checks.bridge_governance_frozen);
    }

    #[test]
    fn foundation_asset_validation_summary_reports_object_route_and_preview_drift() {
        let mut assets = hala_visualization_2d_assets()
            .into_iter()
            .map(|(name, payload)| (name.to_string(), payload.to_string()))
            .collect::<BTreeMap<_, _>>();
        let workspace_template_text = assets
            .get("visualization_2d_workspace_templates")
            .cloned()
            .expect("workspace templates asset should exist")
            .replacen(
                "\"object_id\": \"result_description_card\"",
                "\"object_id\": \"result_card_v2\"",
                1,
            )
            .replace(
                "\"entry_id\": \"task_scheduler\"",
                "\"entry_id\": \"scheduler_v2\"",
            )
            .replace(
                "\"default_preview_asset\": \"visual_regression_gallery/plot_preview.svg\"",
                "\"default_preview_asset\": \"visual_regression_gallery/preview_mismatch.svg\"",
            );

        assets.insert(
            "visualization_2d_workspace_templates".to_string(),
            workspace_template_text,
        );

        let summary =
            hala_visualization_2d_foundation_asset_validation_summary_from_assets(&assets);

        assert!(!summary.passed);
        assert!(!summary.checks.formal_objects_frozen);
        assert!(!summary.checks.whole_machine_routes_frozen);
        assert!(!summary.checks.preview_surface_routed);
    }

    #[test]
    fn typed_relationship_and_diagnostic_contracts_match_frozen_routes() {
        let packet = visualization_2d_foundation_packet();
        let relationships = hala_visualization_2d_relationship_contracts();
        let diagnostics = hala_visualization_2d_diagnostic_contracts();

        assert_eq!(
            relationships.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            relationships.workflow_relationships.len(),
            packet.workflows.len() + 1
        );
        assert!(relationships.workflow_relationships.iter().any(|item| {
            item.workflow_id == HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID
                && item.relationship_type == "whole_machine_integration"
        }));
        assert_eq!(
            diagnostics.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(diagnostics.required_diagnostic_tags.len(), 3);
        assert_eq!(diagnostics.acceptance_sample_required_tags.len(), 3);
        assert!(diagnostics
            .diagnostic_codes
            .iter()
            .any(|item| item.code == "HALA_VIS2D_ACCEPTANCE_GATE_FAILED"));
    }

    #[test]
    fn typed_performance_baseline_covers_frozen_samples_and_lanes() {
        let packet = visualization_2d_foundation_packet();
        let baseline = hala_visualization_2d_performance_baseline();
        let baseline_sample_ids = baseline
            .baseline_profiles
            .iter()
            .map(|item| item.sample_id.as_str())
            .collect::<Vec<_>>();

        assert_eq!(
            baseline.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            baseline.baseline_profiles.len(),
            packet.acceptance_samples.len()
        );
        assert_eq!(
            baseline.hardware_evaluation_lanes.len(),
            packet.hardware_evaluation_lanes.len()
        );
        assert!(packet
            .acceptance_samples
            .iter()
            .all(|sample| baseline_sample_ids.contains(&sample.sample_id)));
        assert!(baseline
            .baseline_profiles
            .iter()
            .all(|item| item.peak_render_time_ms > 0.0 && item.regression_pass_rate >= 1.0));
    }

    #[test]
    fn external_bridge_plan_helper_matches_frozen_asset_and_typed_packet() {
        let plan = hala_visualization_2d_external_bridge_plan();

        assert_eq!(plan, visualization_2d_foundation_packet().bridge_plan);
        assert_eq!(
            hala_visualization_2d_json_string_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "bridge_id",
            )
            .as_deref(),
            Some(plan.bridge_id)
        );
        assert_eq!(
            hala_visualization_2d_json_string_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "active_bridge",
            )
            .as_deref(),
            Some(plan.active_bridge)
        );
        assert_eq!(
            hala_visualization_2d_json_string_array_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "scope",
            )
            .unwrap_or_default(),
            plan.scope
                .iter()
                .map(|item| (*item).to_string())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            hala_visualization_2d_json_string_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "replacement_stage",
            )
            .as_deref(),
            Some(hala_visualization_2d_stage_name(plan.replacement_stage))
        );
        assert_eq!(
            hala_visualization_2d_json_string_array_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "exit_conditions",
            )
            .unwrap_or_default(),
            plan.exit_conditions
                .iter()
                .map(|item| (*item).to_string())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            hala_visualization_2d_json_string_field_owned(
                VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN_JSON,
                "commitment",
            )
            .as_deref(),
            Some(hala_visualization_2d_commitment_name(plan.commitment))
        );
    }

    #[test]
    fn typed_freeze_manifest_and_workspace_templates_align_with_public_workspace_contracts() {
        let manifest = hala_visualization_2d_foundation_freeze_manifest();
        let templates = hala_visualization_2d_workspace_templates();

        assert_eq!(
            manifest.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            templates.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            manifest.asset_files.len(),
            hala_visualization_2d_asset_names().len()
        );
        assert_eq!(manifest.workspace_entry_id, templates.workspace_entry_id);
        assert_eq!(
            manifest.public_sample_ids,
            hala_visualization_2d_public_sample_ids()
        );
        assert_eq!(
            manifest.stage_exit_criteria,
            hala_visualization_2d_stage_exit_criteria()
        );
        assert_eq!(
            manifest.hardware_evaluation_lanes,
            visualization_2d_foundation_packet()
                .hardware_evaluation_lanes
                .iter()
                .map(|item| (*item).to_string())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            templates.formal_object_templates.len(),
            manifest.formal_objects.len()
        );
        assert_eq!(templates.whole_machine_entries.len(), 3);
        assert_eq!(
            templates.preview_surface.asset_path,
            typed_visualization_2d_preview_surface_contract().asset_path
        );
        assert_eq!(
            templates
                .foundation_assets
                .get("performance_baseline")
                .map(String::as_str),
            Some("visualization_2d_performance_baseline")
        );
        assert!(templates.package_templates.iter().any(|item| {
            item.workspace_record_kind.as_deref() == Some("visualization_2d_workflow_bundle")
        }));
    }

    #[test]
    fn workspace_template_lookup_helpers_resolve_typed_entries_and_reject_unknown_keys() {
        let chart_template = hala_visualization_2d_workspace_formal_object_template("chart_object")
            .expect("chart object template should be available");
        let result_package_template = hala_visualization_2d_workspace_package_template(
            Some("template.result_object_package.entry"),
            None,
        )
        .expect("result object package template should be available");
        let workflow_bundle_template = hala_visualization_2d_workspace_package_template(
            None,
            Some("visualization_2d_workflow_bundle"),
        )
        .expect("workflow bundle template should be available");
        let whole_machine =
            hala_visualization_2d_workspace_whole_machine_entry("desktop_shell.workspace")
                .expect("desktop shell route should be available");

        assert_eq!(chart_template.template_id, "template.chart_object.core");
        assert_eq!(chart_template.object_id, "chart_object");
        assert_eq!(
            result_package_template.workspace_record_kind.as_deref(),
            Some("visualization_2d_result_object_package")
        );
        assert_eq!(
            workflow_bundle_template.template_id,
            "template.workflow_bundle.entry"
        );
        assert_eq!(whole_machine.entry_id, "desktop_shell.workspace");
        assert_eq!(
            hala_visualization_2d_whole_machine_commitment(),
            typed_visualization_2d_whole_machine_commitment()
        );
        assert_eq!(
            hala_visualization_2d_external_bridges(),
            visualization_2d_foundation_packet()
                .external_bridges
                .to_vec()
        );

        let unknown_object =
            hala_visualization_2d_workspace_formal_object_template("unknown_object")
                .expect_err("unknown formal object template should fail");
        assert_eq!(unknown_object.kind(), std::io::ErrorKind::NotFound);

        let unknown_template =
            hala_visualization_2d_workspace_package_template(Some("template.unknown.entry"), None)
                .expect_err("unknown package template should fail");
        assert_eq!(unknown_template.kind(), std::io::ErrorKind::NotFound);

        let unknown_record_kind = hala_visualization_2d_workspace_package_template(
            None,
            Some("visualization_2d_unknown_record"),
        )
        .expect_err("unknown workspace record kind should fail");
        assert_eq!(unknown_record_kind.kind(), std::io::ErrorKind::NotFound);

        let invalid_selector = hala_visualization_2d_workspace_package_template(None, None)
            .expect_err("package template lookup should require one selector");
        assert_eq!(invalid_selector.kind(), std::io::ErrorKind::InvalidInput);

        let duplicate_selector = hala_visualization_2d_workspace_package_template(
            Some("template.result_object_package.entry"),
            Some("visualization_2d_result_object_package"),
        )
        .expect_err("package template lookup should reject duplicate selectors");
        assert_eq!(duplicate_selector.kind(), std::io::ErrorKind::InvalidInput);
    }

    #[test]
    fn workspace_surface_and_archive_manifest_helpers_match_written_archive() {
        let root = hala_visualization_2d_test_dir("workspace_archive_manifest_helper");
        let workspace_entry = hala_visualization_2d_workspace_entry(true);
        let surface_records = hala_visualization_2d_workspace_surface_records(true)
            .expect("workspace surface records should be available");
        let validation_record =
            hala_visualization_2d_workspace_surface_record("template_validation_report", true)
                .expect("template validation surface record should be available");
        let preview_record =
            hala_visualization_2d_workspace_surface_record("preview_surface", true)
                .expect("preview surface record should be available");
        let manifest = hala_visualization_2d_workspace_archive_manifest(true)
            .expect("workspace archive manifest helper should succeed");
        let written = hala_visualization_2d_archive_public_workspace(&root)
            .expect("public workspace archive should be written");

        assert_eq!(
            surface_records
                .get("template_validation_report")
                .expect("template validation surface record must exist"),
            &validation_record
        );
        assert_eq!(
            validation_record.asset,
            "validation/template_validation_report.json"
        );
        assert_eq!(
            preview_record.surface_id.as_deref(),
            Some(workspace_entry.preview_surface.surface_id)
        );
        assert_eq!(
            preview_record.asset,
            workspace_entry.preview_surface.asset_path
        );
        assert_eq!(
            manifest.workspace_surface_sample_id.as_deref(),
            Some("vis2d_teaching_sample_case")
        );
        assert_eq!(
            manifest
                .workspace_assets
                .get("workspace_entry")
                .map(String::as_str),
            Some("workspace_entry.json")
        );
        assert_eq!(
            manifest
                .metadata_assets
                .get("foundation_asset_validation_summary")
                .map(String::as_str),
            Some("foundation_asset_validation_summary.json")
        );
        assert_eq!(
            manifest
                .metadata_assets
                .get("frozen_asset_alignment_report")
                .map(String::as_str),
            Some("frozen_asset_alignment_report.json")
        );
        assert_eq!(
            manifest
                .workspace_surface_assets
                .get("template_validation_report")
                .map(String::as_str),
            Some("validation/template_validation_report.json")
        );
        assert_eq!(
            hala_visualization_2d_workspace_archive_assets("workspace_surface_assets", true)
                .expect("workspace surface assets should be exposed"),
            manifest.workspace_surface_assets
        );
        assert_eq!(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_surface_assets",
                "template_validation_report",
                true,
            )
            .expect("template validation asset should be exposed"),
            "validation/template_validation_report.json"
        );
        assert_eq!(
            hala_visualization_2d_workspace_archive_asset(
                "workspace_assets",
                "workspace_records",
                true,
            )
            .expect("workspace records asset should be exposed"),
            "workspace_records.json"
        );
        assert_eq!(
            hala_visualization_2d_archive_relative_path(
                &root,
                Path::new(
                    written
                        .get("workspace_surface:template_validation_report")
                        .expect("written archive should contain template validation surface"),
                ),
            )
            .expect("written template validation asset should stay within archive root"),
            "validation/template_validation_report.json"
        );
        assert_eq!(
            hala_visualization_2d_archive_relative_path(
                &root,
                Path::new(
                    written
                        .get("workspace_entry")
                        .expect("written archive should contain workspace entry"),
                ),
            )
            .expect("written workspace entry should stay within archive root"),
            "workspace_entry.json"
        );
        assert!(written.contains_key("foundation_asset_validation_summary"));
        assert!(written.contains_key("frozen_asset_alignment_report"));
        assert!(root
            .join("foundation_asset_validation_summary.json")
            .is_file());
        assert!(root.join("frozen_asset_alignment_report.json").is_file());
        assert!(
            std::fs::read_to_string(root.join("foundation_asset_validation_summary.json"))
                .expect("workspace validation summary should be readable")
                .contains("\"passed\": true")
        );
        assert!(
            std::fs::read_to_string(root.join("frozen_asset_alignment_report.json"))
                .expect("workspace alignment report should be readable")
                .contains("\"passed\": true")
        );

        let unknown_group = hala_visualization_2d_workspace_archive_assets("unknown_assets", true)
            .expect_err("unknown archive asset group should fail");
        assert_eq!(unknown_group.kind(), std::io::ErrorKind::InvalidInput);

        let unknown_asset = hala_visualization_2d_workspace_archive_asset(
            "workspace_surface_assets",
            "unknown_asset",
            true,
        )
        .expect_err("unknown archive asset should fail");
        assert_eq!(unknown_asset.kind(), std::io::ErrorKind::NotFound);

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn capability_commitments_cover_frozen_public_and_internal_capabilities() {
        let packet = visualization_2d_foundation_packet();
        let commitments = hala_visualization_2d_capability_commitments();
        let public_commitments = commitments
            .iter()
            .filter(|item| item.current_commitment == "public_mainline")
            .count();
        let internal_commitments = commitments
            .iter()
            .filter(|item| item.current_commitment == "internal_validation")
            .count();

        assert_eq!(
            commitments.len(),
            packet.public_capabilities.len() + packet.internal_validation_capabilities.len()
        );
        assert_eq!(public_commitments, packet.public_capabilities.len());
        assert_eq!(
            internal_commitments,
            packet.internal_validation_capabilities.len()
        );
        assert!(commitments.iter().any(|item| {
            item.capability_id == "external_bridge_exit_plan"
                && item.promotion_stage.as_deref() == Some("first_usable_capability")
        }));
    }

    #[test]
    fn backflow_contract_matches_packet_targets_and_workflow_relationships() {
        let packet = visualization_2d_foundation_packet();
        let contract = hala_visualization_2d_backflow_contract();
        let route_targets = packet
            .foundation_backflow_targets
            .iter()
            .map(|target| (*target).to_string())
            .collect::<Vec<_>>();
        let workflow_ids = packet
            .workflows
            .iter()
            .map(|workflow| workflow.workflow_id)
            .collect::<Vec<_>>();

        assert_eq!(contract.packet, packet.packet);
        assert_eq!(
            contract.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert!(contract.foundation_freeze_ready);
        assert_eq!(contract.foundation_backflow_targets, route_targets);
        assert_eq!(contract.workflow_relationships.len(), workflow_ids.len());
        assert!(workflow_ids.iter().all(|workflow_id| {
            contract
                .workflow_relationships
                .iter()
                .any(|item| item.workflow_id == *workflow_id)
        }));
        assert_eq!(
            contract.shared_reuse_points.len(),
            contract.required_reuse_kinds.len()
        );
        assert_eq!(
            hala_visualization_2d_foundation_backflow_targets(),
            contract.foundation_backflow_targets
        );
    }

    #[test]
    fn manifest_views_expose_public_sample_ids_and_stage_exit_criteria() {
        let expected_public_samples = HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
            .iter()
            .map(|sample_id| (*sample_id).to_string())
            .collect::<Vec<_>>();
        let expected_stage_exit_criteria = HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA
            .iter()
            .map(|criterion| (*criterion).to_string())
            .collect::<Vec<_>>();

        assert_eq!(
            hala_visualization_2d_public_sample_ids(),
            expected_public_samples
        );
        assert_eq!(
            hala_visualization_2d_stage_exit_criteria(),
            expected_stage_exit_criteria
        );
    }

    #[test]
    fn archive_assets_writes_governance_and_performance_contracts() {
        let root = hala_visualization_2d_test_dir("asset_archive");
        let written = hala_visualization_2d_archive_assets(&root)
            .expect("visualization asset archive should succeed");

        let expected_files = [
            (
                "visualization_2d_capability_commitments",
                "visualization_2d_capability_commitments.json",
            ),
            (
                "visualization_2d_backflow_contract",
                "visualization_2d_backflow_contract.json",
            ),
            (
                "visualization_2d_relationship_contracts",
                "visualization_2d_relationship_contracts.json",
            ),
            (
                "visualization_2d_diagnostic_contracts",
                "visualization_2d_diagnostic_contracts.json",
            ),
            (
                "visualization_2d_external_bridge_plan",
                "visualization_2d_external_bridge_plan.json",
            ),
            (
                "visualization_2d_performance_baseline",
                "visualization_2d_performance_baseline.json",
            ),
            (
                "visualization_2d_foundation_freeze_manifest",
                "visualization_2d_foundation_freeze_manifest.json",
            ),
            (
                "visualization_2d_workspace_templates",
                "visualization_2d_workspace_templates.json",
            ),
        ];

        for (asset_name, file_name) in expected_files {
            assert!(
                written.contains_key(asset_name),
                "archive output should track {asset_name}"
            );
            assert!(
                root.join(file_name).is_file(),
                "archive should write {file_name}"
            );
        }

        assert!(root.join("asset_manifest.json").is_file());

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_foundation_emits_manifest_for_reuse() {
        let root = hala_visualization_2d_test_dir("foundation_archive");
        let written = hala_visualization_2d_archive_foundation(&root)
            .expect("visualization foundation archive should succeed");
        let archive_manifest = std::fs::read_to_string(root.join("archive_manifest.json"))
            .expect("foundation archive manifest should be written");
        let asset_manifest = std::fs::read_to_string(root.join("asset_manifest.json"))
            .expect("foundation archive asset manifest should be written");
        let formal_objects = std::fs::read_to_string(root.join("formal_objects.json"))
            .expect("foundation archive formal objects should be written");
        let validation_summary =
            std::fs::read_to_string(root.join("foundation_asset_validation_summary.json"))
                .expect("foundation archive validation summary should be written");
        let alignment_report =
            std::fs::read_to_string(root.join("frozen_asset_alignment_report.json"))
                .expect("foundation archive alignment report should be written");

        assert!(written.contains_key("asset:visualization_2d_workspace_templates"));
        assert!(written.contains_key("asset:asset_manifest"));
        assert!(written.contains_key("foundation_asset_validation_summary"));
        assert!(written.contains_key("frozen_asset_alignment_report"));
        assert!(written.contains_key("archive_manifest"));
        assert!(archive_manifest
            .contains("\"object_type\": \"hala.visualization_2d_foundation_archive_manifest\""));
        assert!(archive_manifest.contains(&format!(
            "\"version_tag\": \"{}\"",
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        )));
        assert!(archive_manifest.contains("\"stage\": \"foundation_frozen\""));
        assert!(archive_manifest.contains(
            "\"visualization_2d_workspace_templates\": \"assets/visualization_2d_workspace_templates.json\""
        ));
        assert!(
            archive_manifest.contains("\"foundation_readiness\": \"foundation_readiness.json\"")
        );
        assert!(archive_manifest.contains("\"phase_progression\": \"phase_progression.json\""));
        assert!(archive_manifest
            .contains("\"first_usable_readiness_report\": \"first_usable_readiness_report.json\""));
        assert!(archive_manifest.contains(
            "\"foundation_asset_validation_summary\": \"foundation_asset_validation_summary.json\""
        ));
        assert!(archive_manifest
            .contains("\"frozen_asset_alignment_report\": \"frozen_asset_alignment_report.json\""));
        assert!(asset_manifest.contains("\"assets\": ["));
        assert!(formal_objects.contains("\"formal_objects\": ["));
        assert!(validation_summary.contains("\"passed\": true"));
        assert!(alignment_report.contains("\"passed\": true"));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_acceptance_sample_writes_archive_manifest_and_cross_links() {
        let root = hala_visualization_2d_test_dir("sample_archive");
        let archived =
            hala_visualization_2d_archive_acceptance_sample(&root, "vis2d_teaching_sample_case")
                .expect("sample archive should succeed")
                .expect("teaching sample should be discoverable");
        let sample_root = root.join("vis2d_teaching_sample_case");
        let archive_manifest = std::fs::read_to_string(sample_root.join("archive_manifest.json"))
            .expect("archive manifest should be written");
        let sample_manifest = std::fs::read_to_string(
            sample_root
                .join("visual_regression_gallery")
                .join("sample_manifest.json"),
        )
        .expect("sample manifest should be written");

        assert!(archived.contains_key("archive_manifest"));
        assert!(archive_manifest.contains(
            "\"workflow_bundle\": \"visualization_result_object_pack/workflow_bundle.json\""
        ));
        assert!(archive_manifest.contains(
            "\"regression_sample_pack\": \"visual_regression_gallery/regression_sample_pack.json\""
        ));
        assert!(archive_manifest.contains(
            "\"template_validation_report\": \"validation/template_validation_report.json\""
        ));
        assert!(sample_manifest.contains(
            "\"workflow_bundle_asset\": \"visualization_result_object_pack/workflow_bundle.json\""
        ));
        assert!(sample_manifest.contains("\"regression_sample_pack_asset\": \"visual_regression_gallery/regression_sample_pack.json\""));
        assert!(sample_manifest.contains(
            "\"template_validation_report_asset\": \"validation/template_validation_report.json\""
        ));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_result_object_package_writes_direct_archive_surface() {
        let root = hala_visualization_2d_test_dir("result_object_archive");
        let package = typed_visualization_2d_teaching_sample_package();
        let scene_cache_package = typed_visualization_2d_scene_cache_package(
            &format!("{}_scene_cache", package.package_id),
            &package,
            "cpu_reference",
            0,
        );
        let acceptance_report = typed_visualization_2d_acceptance_report(&package, 12.0, 1.0);
        let written = hala_visualization_2d_archive_result_object_package(
            &root,
            &package,
            Some(&scene_cache_package),
            Some(&acceptance_report),
        )
        .expect("direct result object archive should succeed");
        let preview = std::fs::read_to_string(
            root.join("visual_regression_gallery")
                .join("plot_preview.svg"),
        )
        .expect("preview svg should be written");
        let gallery_entry = std::fs::read_to_string(
            root.join("visual_regression_gallery")
                .join("gallery_entry.json"),
        )
        .expect("gallery entry should be written");
        let template_validation_report = std::fs::read_to_string(
            root.join("validation")
                .join("template_validation_report.json"),
        )
        .expect("template validation report should be written");

        assert!(written.contains_key("chart_object"));
        assert!(written.contains_key("plot_scene_cache"));
        assert!(written.contains_key("acceptance_report"));
        assert!(written.contains_key("template_validation_report"));
        assert!(written.contains_key("plot_preview_svg"));
        assert!(root
            .join("visualization_result_object_pack")
            .join("plot_result_package.json")
            .is_file());
        assert!(root
            .join("validation")
            .join("template_validation_report.json")
            .is_file());
        assert!(preview.contains("<svg"));
        assert!(preview.contains("sin(x)"));
        assert!(template_validation_report.contains("\"passed\": true"));
        assert!(template_validation_report.contains("\"template.scene_cache_package.entry\""));
        assert!(gallery_entry.contains(
            "\"template_validation_asset\": \"validation/template_validation_report.json\""
        ));
        assert!(gallery_entry.contains(
            "\"acceptance_report_asset\": \"visual_regression_gallery/acceptance_report.json\""
        ));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_result_object_package_rejects_mismatched_companion_assets() {
        let root = hala_visualization_2d_test_dir("result_object_archive_invalid");
        let package = typed_visualization_2d_teaching_sample_package();
        let mut scene_cache_package = typed_visualization_2d_scene_cache_package(
            &format!("{}_scene_cache", package.package_id),
            &package,
            "cpu_reference",
            0,
        );
        scene_cache_package.chart_id = "wrong_chart_id".to_string();
        let scene_cache_error = hala_visualization_2d_archive_result_object_package(
            &root,
            &package,
            Some(&scene_cache_package),
            None,
        )
        .expect_err("mismatched scene cache should fail");

        let mut acceptance_report = typed_visualization_2d_acceptance_report(&package, 12.0, 1.0);
        acceptance_report.package_id = "wrong_package_id".to_string();
        let report_error = hala_visualization_2d_archive_result_object_package(
            &root,
            &package,
            None,
            Some(&acceptance_report),
        )
        .expect_err("mismatched acceptance report should fail");

        assert_eq!(scene_cache_error.kind(), io::ErrorKind::InvalidInput);
        assert_eq!(report_error.kind(), io::ErrorKind::InvalidInput);

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn template_validation_report_detects_chart_and_scene_cache_route_drift() {
        let mut package = typed_visualization_2d_teaching_sample_package();
        package.chart_object.integration_targets = vec!["desktop_shell.workspace".to_string()];
        let mut scene_cache_package = typed_visualization_2d_scene_cache_package(
            &format!("{}_scene_cache", package.package_id),
            &package,
            "cpu_reference",
            0,
        );
        scene_cache_package.chart_id = "wrong_chart_id".to_string();
        scene_cache_package.integration_targets = vec!["desktop_shell.workspace".to_string()];

        let report =
            hala_visualization_2d_template_validation_report(&package, Some(&scene_cache_package));

        assert!(!report.passed);
        assert_eq!(
            report
                .contract_mismatches
                .get("chart_object.integration_targets"),
            Some(&vec![
                "task_scheduler".to_string(),
                "project_space".to_string(),
            ])
        );
        assert_eq!(
            report
                .contract_mismatches
                .get("scene_cache_package.chart_id"),
            Some(&vec![
                format!("expected={}", package.chart_object.chart_id),
                "actual=wrong_chart_id".to_string(),
            ])
        );
        assert_eq!(
            report
                .contract_mismatches
                .get("scene_cache_package.integration_targets"),
            Some(&vec![
                "task_scheduler".to_string(),
                "project_space".to_string(),
            ])
        );
        assert_eq!(
            report
                .diagnostics
                .first()
                .map(|diagnostic| diagnostic.code.as_str()),
            Some("HALA_VIS2D_TEMPLATE_VALIDATION_FAILED")
        );
    }

    #[test]
    fn archive_result_object_package_rejects_workspace_template_drift() {
        let root = hala_visualization_2d_test_dir("result_object_archive_template_drift");
        let mut package = typed_visualization_2d_teaching_sample_package();
        package.chart_object.integration_targets = vec!["desktop_shell.workspace".to_string()];

        let error =
            hala_visualization_2d_archive_result_object_package(&root, &package, None, None)
                .expect_err("template drift should fail archive validation");

        assert_eq!(error.kind(), io::ErrorKind::InvalidInput);
        assert!(error
            .to_string()
            .contains("does not satisfy the frozen workspace templates"));
        assert!(error
            .to_string()
            .contains("chart_object.integration_targets"));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn archive_result_object_package_preserves_runtime_diagnostics_in_json_assets() {
        let root = hala_visualization_2d_test_dir("result_object_archive_diagnostics");
        let package = typed_visualization_2d_teaching_sample_package();
        let scene_cache_package = typed_visualization_2d_scene_cache_package(
            &format!("{}_scene_cache", package.package_id),
            &package,
            "cuda_preview",
            0,
        );
        let acceptance_report = typed_visualization_2d_acceptance_report(&package, 40.0, 0.5);
        let _written = hala_visualization_2d_archive_result_object_package(
            &root,
            &package,
            Some(&scene_cache_package),
            Some(&acceptance_report),
        )
        .expect("diagnostic archive should succeed");
        let scene_cache_json = std::fs::read_to_string(
            root.join("render_scene_cache_pack")
                .join("plot_scene_cache.json"),
        )
        .expect("scene cache json should be written");
        let acceptance_report_json = std::fs::read_to_string(
            root.join("visual_regression_gallery")
                .join("acceptance_report.json"),
        )
        .expect("acceptance report json should be written");

        assert!(scene_cache_json.contains("\"HALA_VIS2D_CUDA_STRATEGY_WITHOUT_WORKSPACE\""));
        assert!(acceptance_report_json.contains("\"HALA_VIS2D_ACCEPTANCE_GATE_FAILED\""));
        assert!(acceptance_report_json.contains("\"diagnostics\": ["));

        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn preview_svg_scatter_plot_omits_polyline_connections() {
        let mut package = typed_visualization_2d_teaching_sample_package();
        package.chart_object.plot_kind = Visualization2DPlotKind::Scatter;
        package.axis_config_table.legend_enabled = false;

        let preview = hala_visualization_2d_preview_svg_from_result_object_package(&package);

        assert!(preview.contains("<circle"));
        assert!(!preview.contains("<polyline fill=\"none\" stroke="));
    }

    #[test]
    fn preview_svg_stem_line_style_emits_series_guides_without_polyline() {
        let mut package = typed_visualization_2d_teaching_sample_package();
        package.axis_config_table.legend_enabled = false;
        for entry in package.style_archive.entries.iter_mut() {
            entry.line_style = Visualization2DLineStyle::Stem;
        }

        let preview = hala_visualization_2d_preview_svg_from_result_object_package(&package);

        assert!(preview.contains("stroke=\"#004E89\""));
        assert!(preview.contains("stroke=\"#FF6B35\""));
        assert!(!preview.contains("<polyline fill=\"none\" stroke=\"#004E89\""));
        assert!(!preview.contains("<polyline fill=\"none\" stroke=\"#FF6B35\""));
    }
}
