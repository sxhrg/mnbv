//! Shared 2D scientific visualization foundation contracts.

use std::collections::BTreeMap;
use std::f64::consts::PI;

use crate::ffi::HALA_OK;

pub const HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION: u32 = 1;
pub const HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG: &str = "hala.visualization.2d.foundation.v1";
pub const HALA_VISUALIZATION_2D_FOUNDATION_PACKET: &str = "P1-VIS2D-FOUNDATION-001";
pub const HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID: &str =
    "workspace_entry.visualization_2d_foundation";

pub const HALA_VISUALIZATION_2D_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_VISUALIZATION_2D_REFERENCE_PROFILES: [&str; 3] = [
    "matlab_graphics_workflow_reference",
    "mathematica_notebook_visual_explanation_threshold",
    "vtk_visual_result_interpretation_threshold",
];

pub const HALA_VISUALIZATION_2D_SHARED_FOUNDATION_ALIGNMENT: [(&str, &str); 5] = [
    ("error_model", "runtime.error_model"),
    ("diagnostic_tags", "runtime.diagnostic_tags"),
    ("memory_pool", "memory.object_pool"),
    ("tensor_sparse_container", "array.tensor_sparse_container"),
    ("numeric_core", "numeric.special_function_core"),
];

pub const HALA_VISUALIZATION_2D_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_scientific_plot_primitive_batch",
    "avx512_point_cloud_postprocess_batch",
    "cuda_volume_slice_and_flow_render",
];

pub const HALA_VISUALIZATION_2D_FOUNDATION_BACKFLOW_TARGETS: [&str; 8] = [
    "document_02/shared_visualization_object_contracts/visualization_2d_formal_object_bundle",
    "document_02/unified_runtime_and_error_model/visualization_2d_error_model",
    "document_02/unified_runtime_and_error_model/visualization_2d_diagnostic_tags",
    "document_02/unified_memory_allocator_and_object_pool/visualization_2d_scene_cache_pooling_contract",
    "document_02/array_tensor_and_sparse_container/visualization_2d_series_binding_exchange",
    "document_02/numeric_and_special_function_core/visualization_2d_analytical_sample_kernels",
    "document_02/shared_workflow_templates/visualization_2d_teaching_and_reproduction_templates",
    "document_02/shared_performance_baselines/visualization_2d_render_regression_baseline",
];

pub const HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS: [&str; 2] = [
    "vis2d_teaching_sample_case",
    "vis3d_reproduction_slice_case",
];

pub const HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA: [&str; 7] = [
    "formal object semantics frozen",
    "capability commitments and relationship contracts archived as project assets",
    "diagnostic contracts, performance baseline, and document-02 backflow contract archived with acceptance evidence",
    "template asset and workspace entry archived without ad-hoc scripts",
    "shared reuse points and document-02 writeback targets frozen",
    "bridge scope and exit conditions documented",
    "desktop shell workspace, task scheduler, and project space routing frozen",
];

pub const HALA_VISUALIZATION_2D_PHASE_PROGRESSION: [Visualization2DPhaseProgressionStep; 4] = [
    Visualization2DPhaseProgressionStep {
        stage: Visualization2DStage::FoundationFrozen,
        focus: "freeze formal chart, axis, style, explanation, routing, and governance contracts before capability promotion",
    },
    Visualization2DPhaseProgressionStep {
        stage: Visualization2DStage::FirstUsableCapability,
        focus: "promote native result archive, scene cache, regression gallery preview, and retire the optional matplotlib preview bridge",
    },
    Visualization2DPhaseProgressionStep {
        stage: Visualization2DStage::CrossModuleCoordination,
        focus: "expand the frozen visualization surface across desktop shell, task scheduler, project space, and document-02 writeback reuse",
    },
    Visualization2DPhaseProgressionStep {
        stage: Visualization2DStage::PerformanceClosure,
        focus: "close avx2, avx512, and cuda evaluation lanes with stable preview throughput and regression baselines",
    },
];

pub const HALA_VISUALIZATION_2D_PUBLIC_CAPABILITIES: [&str; 7] = [
    "formal_chart_object",
    "formal_axis_config_table",
    "formal_series_style_archive",
    "formal_result_description_card",
    "result_object_package_entry",
    "scene_cache_package_entry",
    "visual_regression_gallery_entry",
];

pub const HALA_VISUALIZATION_2D_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "matlab_graphics_workflow_reference",
    "mathematica_notebook_result_explanation_threshold",
    "vtk_result_interpretation_threshold",
    "avx2_primitive_batch_evaluation",
    "avx512_point_cloud_postprocess_evaluation",
    "cuda_flow_render_evaluation",
    "external_bridge_exit_plan",
];

const HALA_VISUALIZATION_2D_DEFAULT_COLORS: [&str; 6] = [
    "#004E89", "#FF6B35", "#2A9D8F", "#6C757D", "#8D99AE", "#E63946",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DStage {
    FoundationFrozen,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DPlotKind {
    Line,
    Scatter,
    Bar,
    Histogram,
    Contour,
    Heatmap,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DAxisScale {
    Linear,
    Log10,
    SymLog,
    Category,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Visualization2DLineStyle {
    Solid,
    Dash,
    Dot,
    DashDot,
    Stem,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Visualization2DDiagnosticRecord {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: BTreeMap<String, String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DSeriesBinding {
    pub series_id: String,
    pub label: String,
    pub x_values: Vec<f64>,
    pub y_values: Vec<f64>,
    pub point_count: usize,
    pub observation_count: usize,
    pub finite_observation_count: usize,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DChartObject {
    pub chart_id: String,
    pub display_name: String,
    pub plot_kind: Visualization2DPlotKind,
    pub x_axis_id: String,
    pub y_axis_id: String,
    pub integration_targets: Vec<String>,
    pub shared_runtime_alignment: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub series: Vec<Visualization2DSeriesBinding>,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DAxisConfigTable {
    pub axis_table_id: String,
    pub x_label: String,
    pub y_label: String,
    pub x_scale: Visualization2DAxisScale,
    pub y_scale: Visualization2DAxisScale,
    pub x_limits: Option<(f64, f64)>,
    pub y_limits: Option<(f64, f64)>,
    pub grid_enabled: bool,
    pub legend_enabled: bool,
    pub tick_count: usize,
    pub aspect_mode: String,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DSeriesStyleEntry {
    pub series_id: String,
    pub label: String,
    pub color_hex: String,
    pub line_style: Visualization2DLineStyle,
    pub marker: String,
    pub line_width: f64,
    pub marker_size: f64,
    pub alpha: f64,
    pub z_index: i32,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DSeriesStyleArchive {
    pub archive_id: String,
    pub palette_id: String,
    pub entries: Vec<Visualization2DSeriesStyleEntry>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DResultDescriptionCard {
    pub result_id: String,
    pub title: String,
    pub summary: String,
    pub interpretation: String,
    pub scenario: String,
    pub evidence_assets: Vec<String>,
    pub runtime_alignment: Vec<String>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DResultObjectPackage {
    pub package_id: String,
    pub chart_object: Visualization2DChartObject,
    pub axis_config_table: Visualization2DAxisConfigTable,
    pub style_archive: Visualization2DSeriesStyleArchive,
    pub description_card: Visualization2DResultDescriptionCard,
    pub workspace_targets: Vec<String>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub asset_path: String,
    pub status: i32,
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DSceneCachePackage {
    pub cache_id: String,
    pub chart_id: String,
    pub render_strategy_id: String,
    pub allocator_group: String,
    pub object_pool_name: String,
    pub workspace_budget_bytes: u64,
    pub integration_targets: Vec<String>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub asset_path: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DGateEvaluation {
    pub gate: Visualization2DAcceptanceGate,
    pub measured_value: f64,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DAcceptanceReport {
    pub package_id: String,
    pub evaluations: Vec<Visualization2DGateEvaluation>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub passed: bool,
    pub asset_path: String,
    pub schema_version: u32,
    pub version_tag: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DWorkflowBundle {
    pub workflow_id: String,
    pub display_name: String,
    pub sample_id: String,
    pub scenario: String,
    pub reference_profile: String,
    pub result_object_package: Visualization2DResultObjectPackage,
    pub scene_cache_package: Visualization2DSceneCachePackage,
    pub acceptance_report: Visualization2DAcceptanceReport,
    pub integration_targets: Vec<String>,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub status: i32,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DRegressionSamplePack {
    pub pack_id: String,
    pub sample_id: String,
    pub scenario: String,
    pub workflow_id: String,
    pub reference_profile: String,
    pub public_example: bool,
    pub workflow_bundles: Vec<Visualization2DWorkflowBundle>,
    pub result_object_package: Visualization2DResultObjectPackage,
    pub scene_cache_package: Visualization2DSceneCachePackage,
    pub acceptance_report: Visualization2DAcceptanceReport,
    pub diagnostics: Vec<Visualization2DDiagnosticRecord>,
    pub status: i32,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub asset_path: String,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: Visualization2DCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: Visualization2DCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Visualization2DAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: Visualization2DGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: Visualization2DCommitmentLevel,
    pub reference_profile: &'static str,
    pub public_example: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DFormalAssetPack {
    pub pack_id: &'static str,
    pub asset_path: &'static str,
    pub contained_assets: &'static [&'static str],
    pub reuse_workflows: &'static [&'static str],
    pub commitment: Visualization2DCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: Visualization2DStage,
    pub commitment: Visualization2DCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Visualization2DAcceptanceSample {
    pub sample_id: &'static str,
    pub stage: Visualization2DStage,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub sample_builder_id: &'static str,
    pub asset_path: &'static str,
    pub render_strategy_id: &'static str,
    pub peak_render_time_ms: f64,
    pub regression_pass_rate: f64,
    pub expected_diagnostic_tags: &'static [&'static str],
    pub commitment: Visualization2DCommitmentLevel,
    pub public_example: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: Visualization2DCommitmentLevel,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DExternalBridgePlan {
    pub bridge_id: &'static str,
    pub active_bridge: &'static str,
    pub scope: &'static [&'static str],
    pub replacement_stage: Visualization2DStage,
    pub exit_conditions: &'static [&'static str],
    pub commitment: Visualization2DCommitmentLevel,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWholeMachineCommitment {
    pub entry_id: &'static str,
    pub current_commitment: Visualization2DCommitmentLevel,
    pub delivery_stage: Visualization2DStage,
    pub integration_targets: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DPreviewSurfaceContract {
    pub surface_id: &'static str,
    pub asset_path: &'static str,
    pub bridge_exit_conditions: &'static [&'static str],
    pub required_contract_assets: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWholeMachineRoute {
    pub entry_id: &'static str,
    pub accepted_record_kinds: &'static [&'static str],
    pub required_assets: &'static [&'static str],
    pub required_contract_assets: &'static [&'static str],
    pub default_preview_asset: Option<&'static str>,
    pub required_diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspaceEntry {
    pub entry_id: &'static str,
    pub version_tag: &'static str,
    pub current_commitment: Visualization2DCommitmentLevel,
    pub delivery_stage: Visualization2DStage,
    pub integration_targets: &'static [&'static str],
    pub workflow_bundle_assets: Vec<String>,
    pub sample_pack_assets: Vec<String>,
    pub public_sample_ids: &'static [&'static str],
    pub governance_assets: &'static [(&'static str, &'static str)],
    pub asset_manifest_asset: &'static str,
    pub workspace_record_asset: &'static str,
    pub foundation_packet_asset: &'static str,
    pub foundation_manifest_asset: &'static str,
    pub workspace_template_asset: &'static str,
    pub preview_surface: Visualization2DPreviewSurfaceContract,
    pub whole_machine_commitment: Visualization2DWholeMachineCommitment,
    pub whole_machine_routes: &'static [Visualization2DWholeMachineRoute],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspaceSurfaceRecord {
    pub kind: &'static str,
    pub sample_id: String,
    pub asset: String,
    pub surface_id: Option<&'static str>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DFoundationFreezeManifest {
    pub object_type: &'static str,
    pub packet: &'static str,
    pub stage: Visualization2DStage,
    pub version_tag: &'static str,
    pub asset_files: &'static [&'static str],
    pub formal_governance_assets: &'static [(&'static str, &'static str)],
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_only_capabilities: &'static [&'static str],
    pub formal_objects: &'static [Visualization2DFormalObject],
    pub formal_asset_packs: &'static [Visualization2DFormalAssetPack],
    pub workflows_served: &'static [Visualization2DWorkflowContract],
    pub template_assets: &'static [Visualization2DTemplateAsset],
    pub stage_deliverables: &'static [Visualization2DStageDeliverable],
    pub asset_paths: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub shared_foundation_alignment: &'static [(&'static str, &'static str)],
    pub reference_profiles: &'static [&'static str],
    pub workspace_entry_id: &'static str,
    pub backflow_contract_asset: &'static str,
    pub foundation_backflow_targets: &'static [&'static str],
    pub public_sample_ids: &'static [&'static str],
    pub stage_exit_criteria: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub external_bridge_count: usize,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspaceFormalObjectTemplate {
    pub template_id: &'static str,
    pub object_id: &'static str,
    pub asset_kind: &'static str,
    pub schema_version: u32,
    pub required_fields: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub runtime_alignment: &'static [&'static str],
    pub entry_fields: &'static [&'static str],
    pub explanation_reference_profiles: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspacePackageTemplate {
    pub template_id: &'static str,
    pub asset_kind: &'static str,
    pub required_objects: &'static [&'static str],
    pub required_fields: &'static [&'static str],
    pub workspace_record_kind: Option<&'static str>,
    pub runtime_alignment: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspaceTemplates {
    pub object_type: &'static str,
    pub version_tag: &'static str,
    pub workspace_entry_id: &'static str,
    pub foundation_assets: &'static [(&'static str, &'static str)],
    pub formal_object_templates: &'static [Visualization2DWorkspaceFormalObjectTemplate],
    pub package_templates: &'static [Visualization2DWorkspacePackageTemplate],
    pub whole_machine_entries: &'static [Visualization2DWholeMachineRoute],
    pub preview_surface: Visualization2DPreviewSurfaceContract,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DWorkspaceArchiveManifest {
    pub object_type: &'static str,
    pub packet: &'static str,
    pub stage: Visualization2DStage,
    pub schema_version: u32,
    pub version_tag: &'static str,
    pub archive_manifest_asset: &'static str,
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

#[derive(Clone, Debug, PartialEq)]
pub struct Visualization2DFoundationReadiness {
    pub packet: &'static str,
    pub current_stage: Visualization2DStage,
    pub promotion_target: Visualization2DStage,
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
    pub gate_statuses: Vec<(&'static str, bool)>,
    pub blocking_items: Vec<&'static str>,
    pub promotion_ready: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Visualization2DPhaseProgressionStep {
    pub stage: Visualization2DStage,
    pub focus: &'static str,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Visualization2DFirstUsableReadinessReport {
    pub packet: &'static str,
    pub current_stage: Visualization2DStage,
    pub target_stage: Visualization2DStage,
    pub target_stage_focus: &'static str,
    pub status: &'static str,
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
    pub pending_promotion_capability_ids: Vec<&'static str>,
    pub blocking_bridge_ids: Vec<&'static str>,
    pub missing_delivery_categories: Vec<&'static str>,
    pub blocking_reasons: Vec<&'static str>,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Visualization2DFoundationPacket {
    pub packet: &'static str,
    pub version_tag: &'static str,
    pub stage: Visualization2DStage,
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub formal_objects: &'static [Visualization2DFormalObject],
    pub formal_asset_packs: &'static [Visualization2DFormalAssetPack],
    pub workflows: &'static [Visualization2DWorkflowContract],
    pub acceptance_gates: &'static [Visualization2DAcceptanceGate],
    pub acceptance_samples: &'static [Visualization2DAcceptanceSample],
    pub template_assets: &'static [Visualization2DTemplateAsset],
    pub stage_deliverables: &'static [Visualization2DStageDeliverable],
    pub external_bridges: &'static [Visualization2DExternalBridge],
    pub bridge_plan: Visualization2DExternalBridgePlan,
    pub asset_paths: &'static [&'static str],
    pub runtime_alignment: &'static [&'static str],
    pub shared_foundation_alignment: &'static [(&'static str, &'static str)],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub hardware_evaluation_lanes: &'static [&'static str],
    pub foundation_backflow_targets: &'static [&'static str],
}

pub const HALA_VISUALIZATION_2D_FORMAL_OBJECTS: [Visualization2DFormalObject; 4] = [
    Visualization2DFormalObject {
        object_id: "chart_object",
        display_name: "Chart Object",
        asset_path: "visualization_result_object_pack/chart_object",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "result_object_modeling_and_expression_boundary_confirmation",
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration",
        ],
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
    },
    Visualization2DFormalObject {
        object_id: "axis_config_table",
        display_name: "Axis Config Table",
        asset_path: "render_scene_cache_pack/axis_config_table",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration",
        ],
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
    },
    Visualization2DFormalObject {
        object_id: "series_style_archive",
        display_name: "Series Style Archive",
        asset_path: "render_scene_cache_pack/series_style_archive",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        required_by_workflows: &["render_strategy_and_graphic_configuration"],
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
    },
    Visualization2DFormalObject {
        object_id: "result_description_card",
        display_name: "Result Description Card",
        asset_path: "visualization_result_object_pack/result_description_card",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "result_object_modeling_and_expression_boundary_confirmation",
            "render_strategy_and_graphic_configuration",
        ],
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
    },
];

pub const HALA_VISUALIZATION_2D_WORKFLOWS: [Visualization2DWorkflowContract; 3] = [
    Visualization2DWorkflowContract {
        workflow_id: "result_object_modeling_and_expression_boundary_confirmation",
        display_name: "Result Object Modeling And Expression Boundary Confirmation",
        required_objects: &["chart_object", "result_description_card"],
        outputs: &["chart_object", "result_description_card"],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        reference_profile: "matlab_graphics_workflow_reference",
    },
    Visualization2DWorkflowContract {
        workflow_id: "data_ingress_and_view_asset_loading",
        display_name: "Data Ingress And View Asset Loading",
        required_objects: &["chart_object", "axis_config_table"],
        outputs: &["chart_object", "axis_config_table", "scene_cache_package"],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        reference_profile: "matlab_graphics_workflow_reference",
    },
    Visualization2DWorkflowContract {
        workflow_id: "render_strategy_and_graphic_configuration",
        display_name: "Render Strategy And Graphic Configuration",
        required_objects: &[
            "chart_object",
            "axis_config_table",
            "series_style_archive",
            "result_description_card",
        ],
        outputs: &[
            "result_object_package",
            "scene_cache_package",
            "visual_regression_gallery",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        reference_profile: "vtk_visual_result_interpretation_threshold",
    },
];

pub const HALA_VISUALIZATION_2D_FORMAL_ASSET_PACKS: [Visualization2DFormalAssetPack; 3] = [
    Visualization2DFormalAssetPack {
        pack_id: "visualization_result_object_pack",
        asset_path: "visualization_result_object_pack",
        contained_assets: &[
            "visualization_result_object_pack/chart_object",
            "visualization_result_object_pack/result_description_card",
            "visualization_result_object_pack/plot_result_package",
        ],
        reuse_workflows: &[
            "result_object_modeling_and_expression_boundary_confirmation",
            "render_strategy_and_graphic_configuration",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
    },
    Visualization2DFormalAssetPack {
        pack_id: "render_scene_cache_pack",
        asset_path: "render_scene_cache_pack",
        contained_assets: &[
            "render_scene_cache_pack/axis_config_table",
            "render_scene_cache_pack/series_style_archive",
            "render_scene_cache_pack/plot_scene_cache",
        ],
        reuse_workflows: &[
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
    },
    Visualization2DFormalAssetPack {
        pack_id: "visual_regression_gallery",
        asset_path: "visual_regression_gallery",
        contained_assets: &[
            "visual_regression_gallery/vis2d_teaching_sample",
            "visual_regression_gallery/vis3d_reproduction_slice_report",
            "visual_regression_gallery/baseline_gallery",
        ],
        reuse_workflows: &[
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
    },
];

pub const HALA_VISUALIZATION_2D_ACCEPTANCE_GATES: [Visualization2DAcceptanceGate; 3] = [
    Visualization2DAcceptanceGate {
        gate_id: "vis2d_functional_completeness_gate",
        dimension: Visualization2DGateDimension::FunctionalCompleteness,
        metric_id: "functional_completeness_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "visualization_result_object_pack/plot_result_package",
            "visualization_2d_capability_commitments",
        ],
    },
    Visualization2DAcceptanceGate {
        gate_id: "vis2d_numerical_stability_gate",
        dimension: Visualization2DGateDimension::NumericalStability,
        metric_id: "finite_value_ratio",
        comparator: ">=",
        threshold: 0.999_999,
        unit: "ratio",
        evidence_assets: &[
            "visualization_result_object_pack/chart_object",
            "visualization_2d_diagnostic_contracts",
        ],
    },
    Visualization2DAcceptanceGate {
        gate_id: "vis2d_performance_ceiling_gate",
        dimension: Visualization2DGateDimension::PerformanceCeiling,
        metric_id: "peak_render_time_ms",
        comparator: "<=",
        threshold: 33.0,
        unit: "ms",
        evidence_assets: &[
            "render_scene_cache_pack/plot_scene_cache",
            "visualization_2d_performance_baseline",
        ],
    },
];

pub const HALA_VISUALIZATION_2D_ACCEPTANCE_SAMPLES: [Visualization2DAcceptanceSample; 3] = [
    Visualization2DAcceptanceSample {
        sample_id: "vis2d_teaching_sample_case",
        stage: Visualization2DStage::FoundationFrozen,
        scenario: "two_d_scientific_plot_teaching_sample",
        workflow_id: "render_strategy_and_graphic_configuration",
        sample_builder_id: "teaching_sample",
        asset_path: "visual_regression_gallery/vis2d_teaching_sample",
        render_strategy_id: "cpu_reference",
        peak_render_time_ms: 12.0,
        regression_pass_rate: 1.0,
        expected_diagnostic_tags: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        public_example: true,
    },
    Visualization2DAcceptanceSample {
        sample_id: "vis3d_reproduction_slice_case",
        stage: Visualization2DStage::FoundationFrozen,
        scenario: "three_d_visualization_research_reproduction_experiment",
        workflow_id: "render_strategy_and_graphic_configuration",
        sample_builder_id: "reproduction_sample",
        asset_path: "visual_regression_gallery/vis3d_reproduction_slice_report",
        render_strategy_id: "cpu_reference",
        peak_render_time_ms: 18.0,
        regression_pass_rate: 1.0,
        expected_diagnostic_tags: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
        ],
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        public_example: true,
    },
    Visualization2DAcceptanceSample {
        sample_id: "vis2d_regression_gallery_case",
        stage: Visualization2DStage::FoundationFrozen,
        scenario: "visual_regression_and_sample_gallery",
        workflow_id: "data_ingress_and_view_asset_loading",
        sample_builder_id: "regression_gallery",
        asset_path: "visual_regression_gallery/baseline_gallery",
        render_strategy_id: "cpu_reference",
        peak_render_time_ms: 20.0,
        regression_pass_rate: 1.0,
        expected_diagnostic_tags: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
        ],
        commitment: Visualization2DCommitmentLevel::InternalValidation,
        public_example: false,
    },
];

pub const HALA_VISUALIZATION_2D_TEMPLATE_ASSETS: [Visualization2DTemplateAsset; 3] = [
    Visualization2DTemplateAsset {
        template_id: "vis2d_teaching_sample",
        scenario: "two_d_scientific_plot_teaching_sample",
        workflow_id: "render_strategy_and_graphic_configuration",
        asset_path: "visual_regression_gallery/vis2d_teaching_sample",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        reference_profile: "matlab_graphics_workflow_reference",
        public_example: true,
    },
    Visualization2DTemplateAsset {
        template_id: "vis3d_reproduction_slice_report",
        scenario: "three_d_visualization_research_reproduction_experiment",
        workflow_id: "render_strategy_and_graphic_configuration",
        asset_path: "visual_regression_gallery/vis3d_reproduction_slice_report",
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        reference_profile: "vtk_visual_result_interpretation_threshold",
        public_example: true,
    },
    Visualization2DTemplateAsset {
        template_id: "visual_regression_baseline_gallery",
        scenario: "visual_regression_and_sample_gallery",
        workflow_id: "data_ingress_and_view_asset_loading",
        asset_path: "visual_regression_gallery/baseline_gallery",
        commitment: Visualization2DCommitmentLevel::InternalValidation,
        reference_profile: "mathematica_notebook_visual_explanation_threshold",
        public_example: false,
    },
];

pub const HALA_VISUALIZATION_2D_STAGE_DELIVERABLES: [Visualization2DStageDeliverable; 8] = [
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "visualization_2d_capability_commitments",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: "visualization_2d_performance_baseline",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &["visualization_algorithm_engineer"],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: "visualization_2d_diagnostic_contracts",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "visualization_2d_relationship_contracts",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_backflow_contract",
        category: "documentation",
        asset_path: "visualization_2d_backflow_contract",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "visualization_2d_workspace_templates",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "visualization_2d_acceptance_samples",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
    Visualization2DStageDeliverable {
        deliverable_id: "foundation_workspace_entry",
        category: "integration",
        asset_path: "workspace_entry.visualization_2d_foundation",
        stage: Visualization2DStage::FoundationFrozen,
        commitment: Visualization2DCommitmentLevel::PublicMainline,
        audience: &[
            "visualization_algorithm_engineer",
            "visualization_application_researcher",
        ],
    },
];

pub const HALA_VISUALIZATION_2D_EXTERNAL_BRIDGES: [Visualization2DExternalBridge; 0] = [];

pub const HALA_VISUALIZATION_2D_BRIDGE_PLAN: Visualization2DExternalBridgePlan =
    Visualization2DExternalBridgePlan {
        bridge_id: "vis2d_native_preview_exit_archive",
        active_bridge: "native_workspace_preview_surface",
        scope: &["native_archive_and_preview_surface"],
        replacement_stage: Visualization2DStage::FirstUsableCapability,
        exit_conditions: &[
            "formal_asset_archive_writer_covers_chart_axis_style_description_package",
            "native_svg_preview_covers_public_samples_and_regression_gallery",
            "workspace_preview_surface_replaces_optional_matplotlib_bridge",
        ],
        commitment: Visualization2DCommitmentLevel::InternalValidation,
    };

pub const HALA_VISUALIZATION_2D_WHOLE_MACHINE_EVIDENCE_ASSETS: [&str; 4] = [
    "visualization_2d_workspace_templates",
    "visualization_2d_backflow_contract",
    "visualization_2d_foundation_freeze_manifest",
    "workspace_entry.visualization_2d_foundation",
];

pub const HALA_VISUALIZATION_2D_WORKSPACE_GOVERNANCE_ASSETS: [(&str, &str); 8] = [
    (
        "acceptance_gates",
        "assets/visualization_2d_acceptance_gates.json",
    ),
    (
        "acceptance_samples",
        "assets/visualization_2d_acceptance_samples.json",
    ),
    (
        "capability_commitments",
        "assets/visualization_2d_capability_commitments.json",
    ),
    (
        "backflow_contract",
        "assets/visualization_2d_backflow_contract.json",
    ),
    (
        "relationship_contracts",
        "assets/visualization_2d_relationship_contracts.json",
    ),
    (
        "diagnostic_contracts",
        "assets/visualization_2d_diagnostic_contracts.json",
    ),
    (
        "external_bridge_plan",
        "assets/visualization_2d_external_bridge_plan.json",
    ),
    (
        "performance_baseline",
        "assets/visualization_2d_performance_baseline.json",
    ),
];

pub const HALA_VISUALIZATION_2D_FOUNDATION_FREEZE_ASSET_FILES: [&str; 10] = [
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
];

pub const HALA_VISUALIZATION_2D_FOUNDATION_FORMAL_GOVERNANCE_ASSETS: [(&str, &str); 7] = [
    (
        "capability_commitments",
        "visualization_2d_capability_commitments",
    ),
    ("backflow_contract", "visualization_2d_backflow_contract"),
    (
        "relationship_contracts",
        "visualization_2d_relationship_contracts",
    ),
    (
        "diagnostic_contracts",
        "visualization_2d_diagnostic_contracts",
    ),
    (
        "external_bridge_plan",
        "visualization_2d_external_bridge_plan",
    ),
    (
        "performance_baseline",
        "visualization_2d_performance_baseline",
    ),
    (
        "workspace_templates",
        "visualization_2d_workspace_templates",
    ),
];

pub const HALA_VISUALIZATION_2D_WORKSPACE_FOUNDATION_ASSETS: [(&str, &str); 6] = [
    (
        "capability_commitments",
        "visualization_2d_capability_commitments",
    ),
    (
        "relationship_contracts",
        "visualization_2d_relationship_contracts",
    ),
    ("backflow_contract", "visualization_2d_backflow_contract"),
    (
        "diagnostic_contracts",
        "visualization_2d_diagnostic_contracts",
    ),
    (
        "performance_baseline",
        "visualization_2d_performance_baseline",
    ),
    ("acceptance_samples", "visualization_2d_acceptance_samples"),
];

pub const HALA_VISUALIZATION_2D_WORKSPACE_FORMAL_OBJECT_TEMPLATES:
    [Visualization2DWorkspaceFormalObjectTemplate; 4] = [
    Visualization2DWorkspaceFormalObjectTemplate {
        template_id: "template.chart_object.core",
        object_id: "chart_object",
        asset_kind: "visualization_result_object_pack/chart_object",
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        required_fields: &[
            "chart_id",
            "display_name",
            "chart_kind",
            "series_bindings",
            "x_axis_id",
            "y_axis_id",
            "integration_targets",
            "shared_runtime_alignment",
            "diagnostic_tags",
            "diagnostics",
        ],
        diagnostic_tags: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
        ],
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        runtime_alignment: &HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT,
        entry_fields: &[],
        explanation_reference_profiles: &[],
    },
    Visualization2DWorkspaceFormalObjectTemplate {
        template_id: "template.axis_config_table.core",
        object_id: "axis_config_table",
        asset_kind: "render_scene_cache_pack/axis_config_table",
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        required_fields: &[
            "axis_table_id",
            "x_label",
            "y_label",
            "x_scale",
            "y_scale",
            "tick_count",
            "aspect_mode",
            "diagnostics",
        ],
        diagnostic_tags: &[],
        integration_targets: &[],
        runtime_alignment: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ],
        entry_fields: &[],
        explanation_reference_profiles: &[],
    },
    Visualization2DWorkspaceFormalObjectTemplate {
        template_id: "template.series_style_archive.core",
        object_id: "series_style_archive",
        asset_kind: "render_scene_cache_pack/series_style_archive",
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        required_fields: &["archive_id", "palette_id", "entries", "diagnostics"],
        diagnostic_tags: &[],
        integration_targets: &[],
        runtime_alignment: &[],
        entry_fields: &[
            "series_id",
            "label",
            "color_hex",
            "line_style",
            "marker",
            "line_width",
            "marker_size",
            "alpha",
            "z_index",
        ],
        explanation_reference_profiles: &[],
    },
    Visualization2DWorkspaceFormalObjectTemplate {
        template_id: "template.result_description_card.core",
        object_id: "result_description_card",
        asset_kind: "visualization_result_object_pack/result_description_card",
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        required_fields: &[
            "result_id",
            "title",
            "summary",
            "interpretation",
            "scenario",
            "evidence_assets",
            "runtime_alignment",
            "diagnostics",
        ],
        diagnostic_tags: &[],
        integration_targets: &[],
        runtime_alignment: &[],
        entry_fields: &[],
        explanation_reference_profiles: &[
            "mathematica_notebook_visual_explanation_threshold",
            "vtk_visual_result_interpretation_threshold",
        ],
    },
];

pub const HALA_VISUALIZATION_2D_WORKSPACE_PACKAGE_TEMPLATES:
    [Visualization2DWorkspacePackageTemplate; 4] = [
    Visualization2DWorkspacePackageTemplate {
        template_id: "template.result_object_package.entry",
        asset_kind: "visualization_result_object_pack/plot_result_package",
        required_objects: &[
            "chart_object",
            "axis_config_table",
            "series_style_archive",
            "result_description_card",
        ],
        required_fields: &[],
        workspace_record_kind: Some("visualization_2d_result_object_package"),
        runtime_alignment: &[],
    },
    Visualization2DWorkspacePackageTemplate {
        template_id: "template.scene_cache_package.entry",
        asset_kind: "render_scene_cache_pack/plot_scene_cache",
        required_objects: &[],
        required_fields: &[
            "cache_id",
            "chart_id",
            "render_strategy_id",
            "allocator_group",
            "object_pool_name",
            "workspace_budget_bytes",
            "integration_targets",
            "diagnostics",
        ],
        workspace_record_kind: Some("visualization_2d_scene_cache_package"),
        runtime_alignment: &["memory.object_pool", "array.tensor_sparse_container"],
    },
    Visualization2DWorkspacePackageTemplate {
        template_id: "template.workflow_bundle.entry",
        asset_kind: "visualization_result_object_pack/workflow_bundle",
        required_objects: &[],
        required_fields: &[
            "workflow_id",
            "display_name",
            "sample_id",
            "scenario",
            "reference_profile",
            "result_object_package",
            "scene_cache_package",
            "acceptance_report",
            "integration_targets",
            "diagnostics",
        ],
        workspace_record_kind: Some("visualization_2d_workflow_bundle"),
        runtime_alignment: &[],
    },
    Visualization2DWorkspacePackageTemplate {
        template_id: "template.regression_sample_pack.entry",
        asset_kind: "visual_regression_gallery/regression_sample_pack",
        required_objects: &[],
        required_fields: &[
            "pack_id",
            "sample_id",
            "scenario",
            "workflow_id",
            "reference_profile",
            "workflow_bundles",
            "result_object_package",
            "scene_cache_package",
            "acceptance_report",
            "diagnostics",
        ],
        workspace_record_kind: Some("visualization_2d_regression_sample_pack"),
        runtime_alignment: &[],
    },
];

pub const HALA_VISUALIZATION_2D_PREVIEW_REQUIRED_CONTRACT_ASSETS: [&str; 2] = [
    "visualization_2d_diagnostic_contracts",
    "visualization_2d_performance_baseline",
];

pub const HALA_VISUALIZATION_2D_DESKTOP_ROUTE: Visualization2DWholeMachineRoute =
    Visualization2DWholeMachineRoute {
        entry_id: "desktop_shell.workspace",
        accepted_record_kinds: &[
            "visualization_2d_result_object_package",
            "visualization_2d_workflow_bundle",
            "visualization_2d_regression_sample_pack",
        ],
        required_assets: &[
            "visualization_result_object_pack",
            "visual_regression_gallery",
        ],
        required_contract_assets: &[
            "visualization_2d_capability_commitments",
            "visualization_2d_relationship_contracts",
            "visualization_2d_backflow_contract",
        ],
        default_preview_asset: Some("visual_regression_gallery/plot_preview.svg"),
        required_diagnostic_tags: &[],
    };

pub const HALA_VISUALIZATION_2D_TASK_SCHEDULER_ROUTE: Visualization2DWholeMachineRoute =
    Visualization2DWholeMachineRoute {
        entry_id: "task_scheduler",
        accepted_record_kinds: &[
            "visualization_2d_workflow_bundle",
            "visualization_2d_scene_cache_package",
        ],
        required_assets: &["render_scene_cache_pack/plot_scene_cache"],
        required_contract_assets: &[
            "visualization_2d_diagnostic_contracts",
            "visualization_2d_performance_baseline",
        ],
        default_preview_asset: None,
        required_diagnostic_tags: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "array.tensor_sparse_container",
        ],
    };

pub const HALA_VISUALIZATION_2D_PROJECT_SPACE_ROUTE: Visualization2DWholeMachineRoute =
    Visualization2DWholeMachineRoute {
        entry_id: "project_space",
        accepted_record_kinds: &[
            "visualization_2d_result_object_package",
            "visualization_2d_acceptance_report",
            "visualization_2d_regression_sample_pack",
        ],
        required_assets: &[
            "visualization_result_object_pack",
            "render_scene_cache_pack",
            "visual_regression_gallery",
        ],
        required_contract_assets: &[
            "visualization_2d_capability_commitments",
            "visualization_2d_relationship_contracts",
            "visualization_2d_backflow_contract",
            "visualization_2d_diagnostic_contracts",
            "visualization_2d_performance_baseline",
        ],
        default_preview_asset: None,
        required_diagnostic_tags: &[],
    };

pub const HALA_VISUALIZATION_2D_WHOLE_MACHINE_ROUTES: [Visualization2DWholeMachineRoute; 3] = [
    HALA_VISUALIZATION_2D_DESKTOP_ROUTE,
    HALA_VISUALIZATION_2D_TASK_SCHEDULER_ROUTE,
    HALA_VISUALIZATION_2D_PROJECT_SPACE_ROUTE,
];

pub const HALA_VISUALIZATION_2D_ASSET_PATHS: [&str; 4] = [
    "visualization_result_object_pack",
    "render_scene_cache_pack",
    "visual_regression_gallery",
    "performance_profiles/foundation_frozen_cpu_baseline",
];

pub const HALA_VISUALIZATION_2D_FOUNDATION: Visualization2DFoundationPacket =
    Visualization2DFoundationPacket {
        packet: HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        stage: Visualization2DStage::FoundationFrozen,
        public_capabilities: &HALA_VISUALIZATION_2D_PUBLIC_CAPABILITIES,
        internal_validation_capabilities: &HALA_VISUALIZATION_2D_INTERNAL_VALIDATION_CAPABILITIES,
        formal_objects: &HALA_VISUALIZATION_2D_FORMAL_OBJECTS,
        formal_asset_packs: &HALA_VISUALIZATION_2D_FORMAL_ASSET_PACKS,
        workflows: &HALA_VISUALIZATION_2D_WORKFLOWS,
        acceptance_gates: &HALA_VISUALIZATION_2D_ACCEPTANCE_GATES,
        acceptance_samples: &HALA_VISUALIZATION_2D_ACCEPTANCE_SAMPLES,
        template_assets: &HALA_VISUALIZATION_2D_TEMPLATE_ASSETS,
        stage_deliverables: &HALA_VISUALIZATION_2D_STAGE_DELIVERABLES,
        external_bridges: &HALA_VISUALIZATION_2D_EXTERNAL_BRIDGES,
        bridge_plan: HALA_VISUALIZATION_2D_BRIDGE_PLAN,
        asset_paths: &HALA_VISUALIZATION_2D_ASSET_PATHS,
        runtime_alignment: &HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT,
        shared_foundation_alignment: &HALA_VISUALIZATION_2D_SHARED_FOUNDATION_ALIGNMENT,
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        reference_profiles: &HALA_VISUALIZATION_2D_REFERENCE_PROFILES,
        hardware_evaluation_lanes: &HALA_VISUALIZATION_2D_HARDWARE_EVALUATION_LANES,
        foundation_backflow_targets: &HALA_VISUALIZATION_2D_FOUNDATION_BACKFLOW_TARGETS,
    };

fn visualization_2d_coverage_ratio(covered: usize, expected: usize) -> f64 {
    if expected == 0 {
        1.0
    } else {
        covered as f64 / expected as f64
    }
}

pub fn visualization_2d_whole_machine_commitment() -> Visualization2DWholeMachineCommitment {
    Visualization2DWholeMachineCommitment {
        entry_id: HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID,
        current_commitment: Visualization2DCommitmentLevel::PublicMainline,
        delivery_stage: Visualization2DStage::FoundationFrozen,
        integration_targets: &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        evidence_assets: &HALA_VISUALIZATION_2D_WHOLE_MACHINE_EVIDENCE_ASSETS,
    }
}

pub fn visualization_2d_preview_surface_contract() -> Visualization2DPreviewSurfaceContract {
    Visualization2DPreviewSurfaceContract {
        surface_id: "native_svg_preview_surface",
        asset_path: "visual_regression_gallery/plot_preview.svg",
        bridge_exit_conditions: HALA_VISUALIZATION_2D_BRIDGE_PLAN.exit_conditions,
        required_contract_assets: &HALA_VISUALIZATION_2D_PREVIEW_REQUIRED_CONTRACT_ASSETS,
    }
}

pub fn visualization_2d_whole_machine_routes() -> &'static [Visualization2DWholeMachineRoute] {
    &HALA_VISUALIZATION_2D_WHOLE_MACHINE_ROUTES
}

pub fn visualization_2d_workspace_entry(public_only: bool) -> Visualization2DWorkspaceEntry {
    let packet = visualization_2d_foundation_packet();
    let workflow_bundle_assets = packet
        .acceptance_samples
        .iter()
        .filter(|sample| !public_only || sample.public_example)
        .map(|sample| format!("workflow_bundles/{}.json", sample.sample_id))
        .collect::<Vec<_>>();
    let sample_pack_assets = packet
        .acceptance_samples
        .iter()
        .filter(|sample| !public_only || sample.public_example)
        .map(|sample| format!("sample_packs/{}.json", sample.sample_id))
        .collect::<Vec<_>>();
    let whole_machine = visualization_2d_whole_machine_commitment();

    Visualization2DWorkspaceEntry {
        entry_id: whole_machine.entry_id,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        current_commitment: whole_machine.current_commitment,
        delivery_stage: whole_machine.delivery_stage,
        integration_targets: whole_machine.integration_targets,
        workflow_bundle_assets,
        sample_pack_assets,
        public_sample_ids: &HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS,
        governance_assets: &HALA_VISUALIZATION_2D_WORKSPACE_GOVERNANCE_ASSETS,
        asset_manifest_asset: "asset_manifest.json",
        workspace_record_asset: "workspace_records.json",
        foundation_packet_asset: "foundation_packet.json",
        foundation_manifest_asset: "foundation_manifest.json",
        workspace_template_asset: "assets/visualization_2d_workspace_templates.json",
        preview_surface: visualization_2d_preview_surface_contract(),
        whole_machine_commitment: whole_machine,
        whole_machine_routes: &HALA_VISUALIZATION_2D_WHOLE_MACHINE_ROUTES,
    }
}

pub fn visualization_2d_foundation_freeze_manifest() -> Visualization2DFoundationFreezeManifest {
    let packet = visualization_2d_foundation_packet();

    Visualization2DFoundationFreezeManifest {
        object_type: "hala.visualization_2d_foundation_freeze_manifest",
        packet: packet.packet,
        stage: packet.stage,
        version_tag: packet.version_tag,
        asset_files: &HALA_VISUALIZATION_2D_FOUNDATION_FREEZE_ASSET_FILES,
        formal_governance_assets: &HALA_VISUALIZATION_2D_FOUNDATION_FORMAL_GOVERNANCE_ASSETS,
        public_capabilities: packet.public_capabilities,
        internal_validation_only_capabilities: packet.internal_validation_capabilities,
        formal_objects: packet.formal_objects,
        formal_asset_packs: packet.formal_asset_packs,
        workflows_served: packet.workflows,
        template_assets: packet.template_assets,
        stage_deliverables: packet.stage_deliverables,
        asset_paths: packet.asset_paths,
        integration_targets: packet.integration_targets,
        shared_foundation_alignment: packet.shared_foundation_alignment,
        reference_profiles: packet.reference_profiles,
        workspace_entry_id: HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID,
        backflow_contract_asset: "visualization_2d_backflow_contract",
        foundation_backflow_targets: packet.foundation_backflow_targets,
        public_sample_ids: &HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS,
        stage_exit_criteria: &HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA,
        hardware_evaluation_lanes: packet.hardware_evaluation_lanes,
        external_bridge_count: packet.external_bridges.len(),
    }
}

pub fn visualization_2d_stage_exit_criteria() -> &'static [&'static str] {
    &HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA
}

pub fn visualization_2d_workflow_contracts() -> &'static [Visualization2DWorkflowContract] {
    &HALA_VISUALIZATION_2D_WORKFLOWS
}

pub fn visualization_2d_workflow_contract(
    workflow_id: &str,
) -> Option<&'static Visualization2DWorkflowContract> {
    HALA_VISUALIZATION_2D_WORKFLOWS
        .iter()
        .find(|workflow| workflow.workflow_id == workflow_id)
}

pub fn visualization_2d_stage_deliverables() -> &'static [Visualization2DStageDeliverable] {
    &HALA_VISUALIZATION_2D_STAGE_DELIVERABLES
}

pub fn visualization_2d_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static Visualization2DStageDeliverable> {
    HALA_VISUALIZATION_2D_STAGE_DELIVERABLES
        .iter()
        .find(|deliverable| deliverable.deliverable_id == deliverable_id)
}

pub fn visualization_2d_workspace_templates() -> Visualization2DWorkspaceTemplates {
    Visualization2DWorkspaceTemplates {
        object_type: "hala.visualization_2d_workspace_templates",
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        workspace_entry_id: HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID,
        foundation_assets: &HALA_VISUALIZATION_2D_WORKSPACE_FOUNDATION_ASSETS,
        formal_object_templates: &HALA_VISUALIZATION_2D_WORKSPACE_FORMAL_OBJECT_TEMPLATES,
        package_templates: &HALA_VISUALIZATION_2D_WORKSPACE_PACKAGE_TEMPLATES,
        whole_machine_entries: &HALA_VISUALIZATION_2D_WHOLE_MACHINE_ROUTES,
        preview_surface: visualization_2d_preview_surface_contract(),
    }
}

pub fn visualization_2d_workspace_formal_object_template(
    object_id: &str,
) -> Option<&'static Visualization2DWorkspaceFormalObjectTemplate> {
    HALA_VISUALIZATION_2D_WORKSPACE_FORMAL_OBJECT_TEMPLATES
        .iter()
        .find(|template| template.object_id == object_id)
}

pub fn visualization_2d_workspace_package_template(
    template_id: &str,
) -> Option<&'static Visualization2DWorkspacePackageTemplate> {
    HALA_VISUALIZATION_2D_WORKSPACE_PACKAGE_TEMPLATES
        .iter()
        .find(|template| template.template_id == template_id)
}

pub fn visualization_2d_workspace_package_template_by_record_kind(
    workspace_record_kind: &str,
) -> Option<&'static Visualization2DWorkspacePackageTemplate> {
    HALA_VISUALIZATION_2D_WORKSPACE_PACKAGE_TEMPLATES
        .iter()
        .find(|template| template.workspace_record_kind == Some(workspace_record_kind))
}

pub fn visualization_2d_whole_machine_route(
    entry_id: &str,
) -> Option<&'static Visualization2DWholeMachineRoute> {
    HALA_VISUALIZATION_2D_WHOLE_MACHINE_ROUTES
        .iter()
        .find(|route| route.entry_id == entry_id)
}

fn visualization_2d_workspace_surface_sample_id(public_only: bool) -> Option<String> {
    visualization_2d_workflow_bundle_names(public_only)
        .into_iter()
        .next()
}

pub fn visualization_2d_workspace_surface_records(
    public_only: bool,
) -> BTreeMap<String, Visualization2DWorkspaceSurfaceRecord> {
    let workspace_entry = visualization_2d_workspace_entry(public_only);
    let Some(sample_id) = visualization_2d_workspace_surface_sample_id(public_only) else {
        return BTreeMap::new();
    };

    BTreeMap::from([
        (
            "chart_object".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_chart_object",
                sample_id: sample_id.clone(),
                asset: "visualization_result_object_pack/chart_object.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "axis_config_table".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_axis_config_table",
                sample_id: sample_id.clone(),
                asset: "render_scene_cache_pack/axis_config_table.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "series_style_archive".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_series_style_archive",
                sample_id: sample_id.clone(),
                asset: "render_scene_cache_pack/series_style_archive.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "result_description_card".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_result_description_card",
                sample_id: sample_id.clone(),
                asset: "visualization_result_object_pack/result_description_card.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "acceptance_report".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_acceptance_report",
                sample_id: sample_id.clone(),
                asset: "visual_regression_gallery/acceptance_report.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "gallery_entry".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_gallery_entry",
                sample_id: sample_id.clone(),
                asset: "visual_regression_gallery/gallery_entry.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "preview_surface".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_preview_surface",
                sample_id: sample_id.clone(),
                asset: workspace_entry.preview_surface.asset_path.to_string(),
                surface_id: Some(workspace_entry.preview_surface.surface_id),
            },
        ),
        (
            "result_object_package".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_result_object_package",
                sample_id: sample_id.clone(),
                asset: "visualization_result_object_pack/plot_result_package.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "scene_cache_package".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_scene_cache_package",
                sample_id: sample_id.clone(),
                asset: "render_scene_cache_pack/plot_scene_cache.json".to_string(),
                surface_id: None,
            },
        ),
        (
            "template_validation_report".to_string(),
            Visualization2DWorkspaceSurfaceRecord {
                kind: "visualization_2d_template_validation_report",
                sample_id,
                asset: "validation/template_validation_report.json".to_string(),
                surface_id: None,
            },
        ),
    ])
}

pub fn visualization_2d_workspace_surface_record(
    record_id: &str,
    public_only: bool,
) -> Option<Visualization2DWorkspaceSurfaceRecord> {
    visualization_2d_workspace_surface_records(public_only).remove(record_id)
}

fn visualization_2d_workspace_archive_governance_assets() -> BTreeMap<String, String> {
    HALA_VISUALIZATION_2D_FOUNDATION_FREEZE_ASSET_FILES
        .iter()
        .map(|asset_name| {
            (
                (*asset_name).to_string(),
                format!("assets/{asset_name}.json"),
            )
        })
        .collect()
}

fn visualization_2d_workspace_archive_metadata_assets() -> BTreeMap<String, String> {
    BTreeMap::from([
        (
            "asset_manifest".to_string(),
            "asset_manifest.json".to_string(),
        ),
        (
            "formal_objects".to_string(),
            "formal_objects.json".to_string(),
        ),
        (
            "foundation_manifest".to_string(),
            "foundation_manifest.json".to_string(),
        ),
        (
            "foundation_packet".to_string(),
            "foundation_packet.json".to_string(),
        ),
        (
            "foundation_readiness".to_string(),
            "foundation_readiness.json".to_string(),
        ),
        (
            "phase_progression".to_string(),
            "phase_progression.json".to_string(),
        ),
        (
            "first_usable_readiness_report".to_string(),
            "first_usable_readiness_report.json".to_string(),
        ),
        (
            "stage_deliverables".to_string(),
            "stage_deliverables.json".to_string(),
        ),
        (
            "template_assets".to_string(),
            "template_assets.json".to_string(),
        ),
    ])
}

pub fn visualization_2d_workspace_archive_manifest(
    public_only: bool,
) -> Visualization2DWorkspaceArchiveManifest {
    let workspace_surface_sample_id = visualization_2d_workspace_surface_sample_id(public_only);
    let workflow_bundle_assets = visualization_2d_workflow_bundle_names(public_only)
        .into_iter()
        .map(|sample_id| {
            (
                sample_id.clone(),
                format!("workflow_bundles/{sample_id}.json"),
            )
        })
        .collect::<BTreeMap<_, _>>();
    let archived_sample_ids = visualization_2d_regression_sample_packs(public_only)
        .into_iter()
        .map(|pack| pack.sample_id)
        .collect::<Vec<_>>();
    let sample_pack_assets = archived_sample_ids
        .iter()
        .map(|sample_id| (sample_id.clone(), format!("sample_packs/{sample_id}.json")))
        .collect::<BTreeMap<_, _>>();
    let sample_archive_roots = archived_sample_ids
        .iter()
        .map(|sample_id| (sample_id.clone(), format!("samples/{sample_id}")))
        .collect::<BTreeMap<_, _>>();
    let workspace_surface_assets = visualization_2d_workspace_surface_records(public_only)
        .into_iter()
        .map(|(record_id, record)| (record_id, record.asset))
        .collect::<BTreeMap<_, _>>();
    let metadata_assets = visualization_2d_workspace_archive_metadata_assets();
    let governance_assets = visualization_2d_workspace_archive_governance_assets();
    let workspace_assets = BTreeMap::from([
        (
            "workspace_entry".to_string(),
            "workspace_entry.json".to_string(),
        ),
        (
            "workspace_records".to_string(),
            "workspace_records.json".to_string(),
        ),
    ]);
    let archive_entry_count = workspace_assets.len()
        + workflow_bundle_assets.len()
        + sample_pack_assets.len()
        + sample_archive_roots.len()
        + workspace_surface_assets.len()
        + metadata_assets.len()
        + governance_assets.len();

    Visualization2DWorkspaceArchiveManifest {
        object_type: "hala.visualization_2d_workspace_archive_manifest",
        packet: HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        stage: Visualization2DStage::FoundationFrozen,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        archive_manifest_asset: "archive_manifest.json",
        public_only,
        workspace_surface_sample_id,
        archived_sample_ids,
        workspace_assets,
        workflow_bundle_assets,
        sample_pack_assets,
        sample_archive_roots,
        workspace_surface_assets,
        metadata_assets,
        governance_assets,
        archive_entry_count,
    }
}

pub fn visualization_2d_workspace_archive_assets(
    asset_group: &str,
    public_only: bool,
) -> Option<BTreeMap<String, String>> {
    let manifest = visualization_2d_workspace_archive_manifest(public_only);
    match asset_group {
        "workspace_assets" => Some(manifest.workspace_assets),
        "workflow_bundle_assets" => Some(manifest.workflow_bundle_assets),
        "sample_pack_assets" => Some(manifest.sample_pack_assets),
        "sample_archive_roots" => Some(manifest.sample_archive_roots),
        "workspace_surface_assets" => Some(manifest.workspace_surface_assets),
        "metadata_assets" => Some(manifest.metadata_assets),
        "governance_assets" => Some(manifest.governance_assets),
        _ => None,
    }
}

pub fn visualization_2d_workspace_archive_asset(
    asset_group: &str,
    asset_id: &str,
    public_only: bool,
) -> Option<String> {
    visualization_2d_workspace_archive_assets(asset_group, public_only)?.remove(asset_id)
}

pub fn visualization_2d_foundation_readiness() -> Visualization2DFoundationReadiness {
    let packet = visualization_2d_foundation_packet();
    let workspace_entry = visualization_2d_workspace_entry(false);
    let expected_deliverable_categories = [
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration",
    ];
    let public_capability_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .public_capabilities
            .iter()
            .filter(|capability| !capability.is_empty())
            .count(),
        packet.public_capabilities.len(),
    );
    let internal_validation_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .internal_validation_capabilities
            .iter()
            .filter(|capability| !capability.is_empty())
            .count(),
        packet.internal_validation_capabilities.len(),
    );
    let formal_object_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .formal_objects
            .iter()
            .filter(|object| {
                !object.object_id.is_empty()
                    && !object.asset_path.is_empty()
                    && !object.required_by_workflows.is_empty()
                    && !object.integration_targets.is_empty()
            })
            .count(),
        packet.formal_objects.len(),
    );
    let workflow_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .workflows
            .iter()
            .filter(|workflow| {
                !workflow.workflow_id.is_empty()
                    && !workflow.reference_profile.is_empty()
                    && !workflow.required_objects.is_empty()
                    && !workflow.outputs.is_empty()
            })
            .count(),
        packet.workflows.len(),
    );
    let stage_deliverable_coverage_ratio = visualization_2d_coverage_ratio(
        expected_deliverable_categories
            .iter()
            .filter(|category| {
                packet
                    .stage_deliverables
                    .iter()
                    .any(|item| item.category == **category)
            })
            .count(),
        expected_deliverable_categories.len(),
    );
    let acceptance_sample_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .acceptance_samples
            .iter()
            .filter(|sample| {
                !sample.sample_id.is_empty()
                    && !sample.workflow_id.is_empty()
                    && !sample.render_strategy_id.is_empty()
                    && !sample.expected_diagnostic_tags.is_empty()
                    && packet
                        .workflows
                        .iter()
                        .any(|workflow| workflow.workflow_id == sample.workflow_id)
            })
            .count(),
        packet.acceptance_samples.len(),
    );
    let public_sample_coverage_ratio = visualization_2d_coverage_ratio(
        HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
            .iter()
            .filter(|sample_id| {
                packet
                    .acceptance_samples
                    .iter()
                    .any(|sample| sample.sample_id == **sample_id && sample.public_example)
            })
            .count(),
        HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len(),
    );
    let whole_machine_route_coverage_ratio = visualization_2d_coverage_ratio(
        HALA_VISUALIZATION_2D_INTEGRATION_TARGETS
            .iter()
            .filter(|route_id| {
                workspace_entry
                    .whole_machine_routes
                    .iter()
                    .any(|route| route.entry_id == **route_id)
            })
            .count(),
        HALA_VISUALIZATION_2D_INTEGRATION_TARGETS.len(),
    );
    let foundation_backflow_target_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .foundation_backflow_targets
            .iter()
            .filter(|target| !target.is_empty())
            .count(),
        packet.foundation_backflow_targets.len(),
    );
    let shared_reuse_point_coverage_ratio = foundation_backflow_target_coverage_ratio;
    let bridge_exit_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .external_bridges
            .iter()
            .filter(|bridge| {
                !bridge.scope.is_empty()
                    && !bridge.replacement_plan.is_empty()
                    && !bridge.exit_condition.is_empty()
            })
            .count()
            + usize::from(
                !packet.bridge_plan.active_bridge.is_empty()
                    && !packet.bridge_plan.scope.is_empty()
                    && !packet.bridge_plan.exit_conditions.is_empty(),
            ),
        packet.external_bridges.len() + 1,
    );
    let shared_foundation_alignment_ratio = visualization_2d_coverage_ratio(
        packet
            .shared_foundation_alignment
            .iter()
            .filter(|(key, value)| !key.is_empty() && !value.is_empty())
            .count(),
        packet.shared_foundation_alignment.len(),
    );
    let reference_profile_coverage_ratio = visualization_2d_coverage_ratio(
        packet
            .reference_profiles
            .iter()
            .filter(|profile| !profile.is_empty())
            .count(),
        packet.reference_profiles.len(),
    );
    let acceptance_pass_ratio = visualization_2d_coverage_ratio(
        packet
            .acceptance_samples
            .iter()
            .filter(|sample| {
                sample.regression_pass_rate >= 1.0
                    && sample.peak_render_time_ms <= 33.0
                    && !sample.expected_diagnostic_tags.is_empty()
            })
            .count(),
        packet.acceptance_samples.len(),
    );
    let public_acceptance_pass_ratio = visualization_2d_coverage_ratio(
        packet
            .acceptance_samples
            .iter()
            .filter(|sample| {
                sample.public_example
                    && sample.regression_pass_rate >= 1.0
                    && sample.peak_render_time_ms <= 33.0
                    && !sample.expected_diagnostic_tags.is_empty()
            })
            .count(),
        HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len(),
    );

    let gate_statuses = vec![
        (
            "public_capability_commitments_frozen",
            public_capability_coverage_ratio >= 1.0,
        ),
        (
            "internal_validation_split_frozen",
            internal_validation_coverage_ratio >= 1.0,
        ),
        (
            "formal_object_semantics_frozen",
            formal_object_coverage_ratio >= 1.0,
        ),
        ("workflow_coverage_frozen", workflow_coverage_ratio >= 1.0),
        (
            "stage_deliverables_complete",
            stage_deliverable_coverage_ratio >= 1.0,
        ),
        (
            "acceptance_samples_frozen",
            acceptance_sample_coverage_ratio >= 1.0,
        ),
        (
            "public_sample_routing_frozen",
            public_sample_coverage_ratio >= 1.0,
        ),
        (
            "whole_machine_routes_frozen",
            whole_machine_route_coverage_ratio >= 1.0,
        ),
        (
            "foundation_backflow_targets_frozen",
            foundation_backflow_target_coverage_ratio >= 1.0,
        ),
        (
            "shared_reuse_points_frozen",
            shared_reuse_point_coverage_ratio >= 1.0,
        ),
        (
            "bridge_exit_plans_frozen",
            bridge_exit_coverage_ratio >= 1.0,
        ),
        (
            "shared_foundation_alignment_frozen",
            shared_foundation_alignment_ratio >= 1.0,
        ),
        (
            "reference_profiles_frozen",
            reference_profile_coverage_ratio >= 1.0,
        ),
        (
            "public_acceptance_gates_passed",
            public_acceptance_pass_ratio >= 1.0,
        ),
        ("acceptance_gates_passed", acceptance_pass_ratio >= 1.0),
    ];
    let blocking_items = gate_statuses
        .iter()
        .filter_map(|(name, passed)| if *passed { None } else { Some(*name) })
        .collect::<Vec<_>>();

    Visualization2DFoundationReadiness {
        packet: packet.packet,
        current_stage: packet.stage,
        promotion_target: packet.bridge_plan.replacement_stage,
        public_capability_count: packet.public_capabilities.len(),
        internal_validation_capability_count: packet.internal_validation_capabilities.len(),
        formal_object_count: packet.formal_objects.len(),
        workflow_count: packet.workflows.len(),
        stage_deliverable_count: packet.stage_deliverables.len(),
        acceptance_sample_count: packet.acceptance_samples.len(),
        public_sample_count: HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len(),
        whole_machine_route_count: workspace_entry.whole_machine_routes.len(),
        foundation_backflow_target_count: packet.foundation_backflow_targets.len(),
        shared_reuse_point_count: packet.foundation_backflow_targets.len(),
        public_capability_coverage_ratio,
        internal_validation_coverage_ratio,
        formal_object_coverage_ratio,
        workflow_coverage_ratio,
        stage_deliverable_coverage_ratio,
        acceptance_sample_coverage_ratio,
        public_sample_coverage_ratio,
        whole_machine_route_coverage_ratio,
        foundation_backflow_target_coverage_ratio,
        shared_reuse_point_coverage_ratio,
        bridge_exit_coverage_ratio,
        shared_foundation_alignment_ratio,
        reference_profile_coverage_ratio,
        public_acceptance_pass_ratio,
        acceptance_pass_ratio,
        gate_statuses,
        blocking_items: blocking_items.clone(),
        promotion_ready: blocking_items.is_empty(),
    }
}

pub fn visualization_2d_phase_progression() -> &'static [Visualization2DPhaseProgressionStep] {
    &HALA_VISUALIZATION_2D_PHASE_PROGRESSION
}

pub fn visualization_2d_phase_progression_step(
    stage: Visualization2DStage,
) -> Option<Visualization2DPhaseProgressionStep> {
    HALA_VISUALIZATION_2D_PHASE_PROGRESSION
        .iter()
        .copied()
        .find(|step| step.stage == stage)
}

pub fn visualization_2d_first_usable_readiness_report() -> Visualization2DFirstUsableReadinessReport
{
    let packet = visualization_2d_foundation_packet();
    let foundation_readiness = visualization_2d_foundation_readiness();
    let required_deliverable_categories = [
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration",
    ];
    let pending_promotion_capability_ids = packet
        .internal_validation_capabilities
        .iter()
        .copied()
        .filter(|capability| *capability == "external_bridge_exit_plan")
        .collect::<Vec<_>>();
    let blocking_bridge_ids = packet
        .external_bridges
        .iter()
        .filter_map(|bridge| {
            if bridge.bridge_id.is_empty() {
                None
            } else {
                Some(bridge.bridge_id)
            }
        })
        .collect::<Vec<_>>();
    let missing_delivery_categories = required_deliverable_categories
        .iter()
        .copied()
        .filter(|category| {
            !packet
                .stage_deliverables
                .iter()
                .any(|deliverable| deliverable.category == *category)
        })
        .collect::<Vec<_>>();
    let mut blocking_reasons = Vec::new();

    if !foundation_readiness.promotion_ready {
        blocking_reasons.push("foundation_readiness");
    }
    if foundation_readiness.acceptance_pass_ratio < 1.0 {
        blocking_reasons.push("acceptance_evidence");
    }
    if pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("promotion_candidates");
    }
    if !missing_delivery_categories.is_empty() {
        blocking_reasons.push("delivery_categories");
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("external_bridges");
    }

    Visualization2DFirstUsableReadinessReport {
        packet: packet.packet,
        current_stage: packet.stage,
        target_stage: packet.bridge_plan.replacement_stage,
        target_stage_focus: visualization_2d_phase_progression_step(
            packet.bridge_plan.replacement_stage,
        )
        .map(|step| step.focus)
        .unwrap_or(""),
        status: if blocking_reasons.is_empty() {
            "ready"
        } else {
            "blocked"
        },
        foundation_ready: foundation_readiness.promotion_ready,
        acceptance_all_passed: foundation_readiness.acceptance_pass_ratio >= 1.0,
        public_capability_count: packet.public_capabilities.len(),
        internal_validation_capability_count: packet.internal_validation_capabilities.len(),
        deliverable_count: packet.stage_deliverables.len(),
        external_bridge_count: packet.external_bridges.len(),
        whole_machine_route_count: visualization_2d_whole_machine_routes().len(),
        integration_target_count: packet.integration_targets.len(),
        reference_profile_count: packet.reference_profiles.len(),
        hardware_evaluation_lane_count: packet.hardware_evaluation_lanes.len(),
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        missing_delivery_categories,
        blocking_reasons,
    }
}

pub fn visualization_2d_foundation_packet() -> Visualization2DFoundationPacket {
    HALA_VISUALIZATION_2D_FOUNDATION
}

fn visualization_2d_text_items(items: &[&str]) -> Vec<String> {
    items.iter().map(|item| (*item).to_string()).collect()
}

fn visualization_2d_context(entries: &[(&str, String)]) -> BTreeMap<String, String> {
    entries
        .iter()
        .map(|(key, value)| ((*key).to_string(), value.clone()))
        .collect()
}

fn visualization_2d_diagnostic(
    code: &str,
    severity: &str,
    message: impl Into<String>,
    context: BTreeMap<String, String>,
) -> Visualization2DDiagnosticRecord {
    Visualization2DDiagnosticRecord {
        code: code.to_string(),
        severity: severity.to_string(),
        message: message.into(),
        context,
    }
}

fn visualization_2d_linear_space(start: f64, end: f64, count: usize) -> Vec<f64> {
    if count <= 1 {
        return vec![start];
    }

    let step = (end - start) / (count.saturating_sub(1) as f64);
    (0..count)
        .map(|index| start + (step * index as f64))
        .collect()
}

fn visualization_2d_series_binding(
    series_id: &str,
    label: &str,
    x_values: Vec<f64>,
    y_values: Vec<f64>,
) -> Visualization2DSeriesBinding {
    let point_count = x_values.len();
    let observation_count = x_values.len() + y_values.len();
    let finite_observation_count = x_values
        .iter()
        .chain(y_values.iter())
        .filter(|value| value.is_finite())
        .count();
    let finite_ratio = if observation_count == 0 {
        1.0
    } else {
        finite_observation_count as f64 / observation_count as f64
    };
    let mut diagnostics = Vec::new();
    if finite_ratio < 1.0 {
        diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_NONFINITE_SERIES_VALUES",
            "warning",
            format!("{series_id} contains non-finite values"),
            visualization_2d_context(&[
                ("series_id", series_id.to_string()),
                ("finite_ratio", format!("{finite_ratio:.6}")),
                ("point_count", point_count.to_string()),
            ]),
        ));
    }
    if x_values.windows(2).any(|window| window[1] < window[0]) {
        diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_NONMONOTONIC_X_AXIS",
            "info",
            format!("{series_id} uses a non-monotonic x-domain"),
            visualization_2d_context(&[("series_id", series_id.to_string())]),
        ));
    }

    Visualization2DSeriesBinding {
        series_id: series_id.to_string(),
        label: label.to_string(),
        x_values,
        y_values,
        point_count,
        observation_count,
        finite_observation_count,
        diagnostics,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: "visualization_result_object_pack/chart_object/series_binding".to_string(),
    }
}

fn visualization_2d_style_entry(
    series_id: &str,
    label: &str,
    color_hex: &str,
    line_style: Visualization2DLineStyle,
) -> Visualization2DSeriesStyleEntry {
    Visualization2DSeriesStyleEntry {
        series_id: series_id.to_string(),
        label: label.to_string(),
        color_hex: color_hex.to_string(),
        line_style,
        marker: String::new(),
        line_width: 1.75,
        marker_size: 5.0,
        alpha: 1.0,
        z_index: 0,
    }
}

fn visualization_2d_acceptance_sample_contract(
    sample_id: &str,
) -> Option<(
    Visualization2DAcceptanceSample,
    Visualization2DWorkflowContract,
)> {
    let sample = HALA_VISUALIZATION_2D_ACCEPTANCE_SAMPLES
        .iter()
        .copied()
        .find(|candidate| candidate.sample_id == sample_id)?;
    let workflow = HALA_VISUALIZATION_2D_WORKFLOWS
        .iter()
        .copied()
        .find(|candidate| candidate.workflow_id == sample.workflow_id)?;
    Some((sample, workflow))
}

fn visualization_2d_build_sample_package(
    sample: Visualization2DAcceptanceSample,
    _workflow: Visualization2DWorkflowContract,
) -> Option<Visualization2DResultObjectPackage> {
    let (
        package_id,
        result_id,
        chart_id,
        display_name,
        x_axis_id,
        y_axis_id,
        axis_table_id,
        x_label,
        y_label,
        x_limits,
        y_limits,
        style_archive_id,
        title,
        summary,
        interpretation,
        evidence_assets,
        series,
    ) = match sample.sample_builder_id {
        "teaching_sample" => {
            let x_values = visualization_2d_linear_space(0.0, 2.0 * PI, 33);
            let sin_values = x_values.iter().map(|value| value.sin()).collect::<Vec<_>>();
            let cos_values = x_values.iter().map(|value| value.cos()).collect::<Vec<_>>();

            (
                "vis2d_teaching_package",
                "vis2d_teaching_card",
                "vis2d_teaching_chart",
                "Teaching Example Chart",
                "x_axis",
                "y_axis",
                "vis2d_teaching_axis",
                "Angle (rad)",
                "Amplitude",
                Some((0.0, 2.0 * PI)),
                Some((-1.1, 1.1)),
                "vis2d_teaching_styles",
                "2D Scientific Plot Teaching Example",
                "A formal teaching sample showing two analytical sequences with shared axis governance.",
                "The result package demonstrates that chart, axis, style and explanation objects can move together as a formal asset.",
                vec!["visual_regression_gallery/vis2d_teaching_sample".to_string()],
                vec![
                    visualization_2d_series_binding("sin_wave", "sin(x)", x_values.clone(), sin_values),
                    visualization_2d_series_binding("cos_wave", "cos(x)", x_values, cos_values),
                ],
            )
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

            (
                "vis3d_reproduction_package",
                "vis3d_reproduction_card",
                "vis3d_reproduction_chart",
                "3D Reproduction Slice Report",
                "iteration_axis",
                "slice_metric_axis",
                "vis3d_reproduction_axis",
                "Iteration",
                "Slice Metric",
                Some((0.0, 11.0)),
                Some((0.0, 1.05)),
                "vis3d_reproduction_styles",
                "3D Visualization Reproduction Slice Report",
                "A formal 2D slice report used inside a 3D visualization reproduction workflow.",
                "The package proves that 2D scientific plotting can act as an official explanation surface for 3D experiment slices without leaving the formal object path.",
                vec!["visual_regression_gallery/vis3d_reproduction_slice_report".to_string()],
                vec![
                    visualization_2d_series_binding(
                        "slice_error_norm",
                        "slice error norm",
                        steps.clone(),
                        error_norm,
                    ),
                    visualization_2d_series_binding(
                        "slice_energy_capture",
                        "slice energy capture",
                        steps,
                        slice_energy,
                    ),
                ],
            )
        }
        "regression_gallery" => {
            let x_values = visualization_2d_linear_space(-3.0, 3.0, 49);
            let profile = x_values
                .iter()
                .map(|value| (-(value * value)).exp() * (3.0 * value).sin())
                .collect::<Vec<_>>();
            let envelope = x_values
                .iter()
                .map(|value| (-(value * value)).exp())
                .collect::<Vec<_>>();

            (
                "vis2d_regression_gallery_package",
                "vis2d_regression_gallery_card",
                "vis2d_regression_gallery_chart",
                "Regression Gallery Baseline",
                "distance_axis",
                "normalized_response_axis",
                "vis2d_regression_gallery_axis",
                "Normalized Distance",
                "Response",
                Some((-3.0, 3.0)),
                Some((-1.1, 1.1)),
                "vis2d_regression_gallery_styles",
                "Visual Regression Baseline Gallery",
                "An internal baseline package used to freeze rendering and explanation regressions.",
                "The package keeps visual regression assets on the formal chart, axis, style, and description path instead of ad-hoc scripts.",
                vec!["visual_regression_gallery/baseline_gallery".to_string()],
                vec![
                    visualization_2d_series_binding(
                        "regression_profile",
                        "regression profile",
                        x_values.clone(),
                        profile,
                    ),
                    visualization_2d_series_binding(
                        "regression_envelope",
                        "regression envelope",
                        x_values,
                        envelope,
                    ),
                ],
            )
        }
        _ => return None,
    };

    let style_entries = match sample.sample_builder_id {
        "teaching_sample" => vec![
            visualization_2d_style_entry(
                "sin_wave",
                "sin(x)",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[0],
                Visualization2DLineStyle::Solid,
            ),
            visualization_2d_style_entry(
                "cos_wave",
                "cos(x)",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[1],
                Visualization2DLineStyle::Solid,
            ),
        ],
        "reproduction_sample" => vec![
            visualization_2d_style_entry(
                "slice_error_norm",
                "slice error norm",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[2],
                Visualization2DLineStyle::Solid,
            ),
            visualization_2d_style_entry(
                "slice_energy_capture",
                "slice energy capture",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[3],
                Visualization2DLineStyle::Dash,
            ),
        ],
        "regression_gallery" => vec![
            visualization_2d_style_entry(
                "regression_profile",
                "regression profile",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[4],
                Visualization2DLineStyle::Solid,
            ),
            visualization_2d_style_entry(
                "regression_envelope",
                "regression envelope",
                HALA_VISUALIZATION_2D_DEFAULT_COLORS[5],
                Visualization2DLineStyle::Dash,
            ),
        ],
        _ => return None,
    };
    let mut style_diagnostics = Vec::new();
    let style_count = style_entries.len();
    let unique_style_count = style_entries
        .iter()
        .map(|entry| entry.series_id.as_str())
        .collect::<std::collections::BTreeSet<_>>()
        .len();
    if unique_style_count != style_count {
        style_diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_DUPLICATE_STYLE_SERIES_ID",
            "warning",
            "style archive contains duplicate series identifiers",
            visualization_2d_context(&[("archive_id", style_archive_id.to_string())]),
        ));
    }

    let style_archive = Visualization2DSeriesStyleArchive {
        archive_id: style_archive_id.to_string(),
        palette_id: "hala.scientific.2d.default".to_string(),
        entries: style_entries,
        diagnostics: style_diagnostics,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: "render_scene_cache_pack/series_style_archive".to_string(),
    };
    let chart_diagnostics = series
        .iter()
        .flat_map(|binding| binding.diagnostics.iter().cloned())
        .collect::<Vec<_>>();
    let axis_diagnostics = Vec::new();
    let mut description_diagnostics = Vec::new();
    if interpretation.trim().is_empty() {
        description_diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_RESULT_INTERPRETATION_EMPTY",
            "warning",
            "result description card is missing interpretation text",
            visualization_2d_context(&[("result_id", result_id.to_string())]),
        ));
    }
    let chart_object = Visualization2DChartObject {
        chart_id: chart_id.to_string(),
        display_name: display_name.to_string(),
        plot_kind: Visualization2DPlotKind::Line,
        x_axis_id: x_axis_id.to_string(),
        y_axis_id: y_axis_id.to_string(),
        integration_targets: visualization_2d_text_items(
            &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        ),
        shared_runtime_alignment: visualization_2d_text_items(
            &HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT,
        ),
        diagnostic_tags: vec![
            "runtime.error_model".to_string(),
            "runtime.diagnostic_tags".to_string(),
            "array.tensor_sparse_container".to_string(),
        ],
        diagnostics: chart_diagnostics,
        series,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: "visualization_result_object_pack/chart_object".to_string(),
    };
    let axis_config_table = Visualization2DAxisConfigTable {
        axis_table_id: axis_table_id.to_string(),
        x_label: x_label.to_string(),
        y_label: y_label.to_string(),
        x_scale: Visualization2DAxisScale::Linear,
        y_scale: Visualization2DAxisScale::Linear,
        x_limits,
        y_limits,
        grid_enabled: true,
        legend_enabled: true,
        tick_count: 6,
        aspect_mode: "auto".to_string(),
        diagnostics: axis_diagnostics,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: "render_scene_cache_pack/axis_config_table".to_string(),
    };
    let description_card = Visualization2DResultDescriptionCard {
        result_id: result_id.to_string(),
        title: title.to_string(),
        summary: summary.to_string(),
        interpretation: interpretation.to_string(),
        scenario: sample.scenario.to_string(),
        evidence_assets,
        runtime_alignment: visualization_2d_text_items(&HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT),
        diagnostics: description_diagnostics,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: "visualization_result_object_pack/result_description_card".to_string(),
    };
    let style_ids = style_archive
        .entries
        .iter()
        .map(|entry| entry.series_id.clone())
        .collect::<std::collections::BTreeSet<_>>();
    let chart_ids = chart_object
        .series
        .iter()
        .map(|binding| binding.series_id.clone())
        .collect::<std::collections::BTreeSet<_>>();
    let mut package_diagnostics = chart_object.diagnostics.clone();
    package_diagnostics.extend(axis_config_table.diagnostics.iter().cloned());
    package_diagnostics.extend(style_archive.diagnostics.iter().cloned());
    package_diagnostics.extend(description_card.diagnostics.iter().cloned());
    if !chart_ids.is_subset(&style_ids) {
        let missing_series_ids = chart_ids
            .difference(&style_ids)
            .cloned()
            .collect::<Vec<_>>()
            .join(",");
        package_diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_STYLE_ARCHIVE_INCOMPLETE",
            "warning",
            "style archive does not cover every chart series",
            visualization_2d_context(&[
                ("package_id", package_id.to_string()),
                ("missing_series_ids", missing_series_ids),
            ]),
        ));
    }

    Some(Visualization2DResultObjectPackage {
        package_id: package_id.to_string(),
        chart_object,
        axis_config_table,
        style_archive,
        description_card,
        workspace_targets: visualization_2d_text_items(&HALA_VISUALIZATION_2D_INTEGRATION_TARGETS),
        diagnostics: package_diagnostics,
        asset_path: "visualization_result_object_pack/plot_result_package".to_string(),
        status: HALA_OK,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
    })
}

fn visualization_2d_functional_completeness_ratio(
    package: &Visualization2DResultObjectPackage,
    regression_pass_rate: f64,
) -> f64 {
    let mut object_score = 0.0;

    if !package.chart_object.series.is_empty() {
        object_score += 1.0;
    }
    if package.axis_config_table.tick_count > 0 {
        object_score += 1.0;
    }
    if !package.style_archive.entries.is_empty() {
        object_score += 1.0;
    }
    if !package.description_card.title.trim().is_empty() {
        object_score += 1.0;
    }

    (object_score / 4.0_f64).min(regression_pass_rate)
}

fn visualization_2d_chart_finite_ratio(package: &Visualization2DResultObjectPackage) -> f64 {
    let total = package
        .chart_object
        .series
        .iter()
        .map(|series| series.observation_count)
        .sum::<usize>();

    if total == 0 {
        return 1.0;
    }

    let finite = package
        .chart_object
        .series
        .iter()
        .map(|series| series.finite_observation_count)
        .sum::<usize>();
    finite as f64 / total as f64
}

pub fn visualization_2d_acceptance_samples(
    public_only: bool,
) -> Vec<Visualization2DAcceptanceSample> {
    HALA_VISUALIZATION_2D_ACCEPTANCE_SAMPLES
        .iter()
        .copied()
        .filter(|sample| !public_only || sample.public_example)
        .collect()
}

pub fn visualization_2d_acceptance_sample(
    sample_id: &str,
) -> Option<Visualization2DAcceptanceSample> {
    HALA_VISUALIZATION_2D_ACCEPTANCE_SAMPLES
        .iter()
        .copied()
        .find(|sample| sample.sample_id == sample_id)
}

pub fn visualization_2d_teaching_sample_package() -> Visualization2DResultObjectPackage {
    let (sample, workflow) =
        visualization_2d_acceptance_sample_contract("vis2d_teaching_sample_case")
            .expect("teaching sample contract must exist");
    visualization_2d_build_sample_package(sample, workflow)
        .expect("teaching sample package builder must succeed")
}

pub fn visualization_2d_reproduction_sample_package() -> Visualization2DResultObjectPackage {
    let (sample, workflow) =
        visualization_2d_acceptance_sample_contract("vis3d_reproduction_slice_case")
            .expect("reproduction sample contract must exist");
    visualization_2d_build_sample_package(sample, workflow)
        .expect("reproduction sample package builder must succeed")
}

pub fn visualization_2d_regression_gallery_package() -> Visualization2DResultObjectPackage {
    let (sample, workflow) =
        visualization_2d_acceptance_sample_contract("vis2d_regression_gallery_case")
            .expect("regression gallery contract must exist");
    visualization_2d_build_sample_package(sample, workflow)
        .expect("regression gallery package builder must succeed")
}

pub fn visualization_2d_acceptance_sample_package(
    sample_id: &str,
) -> Option<Visualization2DResultObjectPackage> {
    let (sample, workflow) = visualization_2d_acceptance_sample_contract(sample_id)?;
    visualization_2d_build_sample_package(sample, workflow)
}

pub fn visualization_2d_scene_cache_package(
    cache_id: &str,
    package: &Visualization2DResultObjectPackage,
    render_strategy_id: &str,
    workspace_budget_bytes: u64,
) -> Visualization2DSceneCachePackage {
    let mut diagnostics = Vec::new();
    if render_strategy_id.starts_with("cuda") && workspace_budget_bytes == 0 {
        diagnostics.push(visualization_2d_diagnostic(
            "HALA_VIS2D_CUDA_STRATEGY_WITHOUT_WORKSPACE",
            "warning",
            "cuda render strategy declared without a workspace budget",
            visualization_2d_context(&[("cache_id", cache_id.to_string())]),
        ));
    }

    Visualization2DSceneCachePackage {
        cache_id: cache_id.to_string(),
        chart_id: package.chart_object.chart_id.clone(),
        render_strategy_id: render_strategy_id.to_string(),
        allocator_group: "visualization_scene_cache".to_string(),
        object_pool_name: "visualization_chart_object_pool".to_string(),
        workspace_budget_bytes,
        integration_targets: visualization_2d_text_items(
            &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        ),
        diagnostics,
        asset_path: "render_scene_cache_pack/plot_scene_cache".to_string(),
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
    }
}

pub fn visualization_2d_acceptance_report(
    package: &Visualization2DResultObjectPackage,
    peak_render_time_ms: f64,
    regression_pass_rate: f64,
) -> Visualization2DAcceptanceReport {
    let packet = visualization_2d_foundation_packet();
    let functional_ratio =
        visualization_2d_functional_completeness_ratio(package, regression_pass_rate);
    let finite_ratio = visualization_2d_chart_finite_ratio(package);
    let mut evaluations = Vec::with_capacity(packet.acceptance_gates.len());
    let mut diagnostics = Vec::new();

    for gate in packet.acceptance_gates {
        let measured_value = match gate.metric_id {
            "functional_completeness_ratio" => functional_ratio,
            "finite_value_ratio" => finite_ratio,
            "peak_render_time_ms" => peak_render_time_ms,
            _ => 0.0,
        };
        let passed = match gate.comparator {
            ">=" => measured_value >= gate.threshold,
            "<=" => measured_value <= gate.threshold,
            _ => false,
        };
        evaluations.push(Visualization2DGateEvaluation {
            gate: *gate,
            measured_value,
            passed,
        });
        if !passed {
            diagnostics.push(visualization_2d_diagnostic(
                "HALA_VIS2D_ACCEPTANCE_GATE_FAILED",
                "warning",
                format!("{} failed", gate.gate_id),
                visualization_2d_context(&[
                    ("metric_id", gate.metric_id.to_string()),
                    ("measured_value", format!("{measured_value:.6}")),
                    ("threshold", format!("{:.6}", gate.threshold)),
                ]),
            ));
        }
    }

    Visualization2DAcceptanceReport {
        package_id: package.package_id.clone(),
        diagnostics,
        passed: evaluations.iter().all(|evaluation| evaluation.passed),
        evaluations,
        asset_path: "visual_regression_gallery/acceptance_report".to_string(),
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
    }
}

pub fn visualization_2d_acceptance_sample_report(
    sample_id: &str,
) -> Option<Visualization2DAcceptanceReport> {
    let sample = visualization_2d_acceptance_sample(sample_id)?;
    let package = visualization_2d_acceptance_sample_package(sample_id)?;
    Some(visualization_2d_acceptance_report(
        &package,
        sample.peak_render_time_ms,
        sample.regression_pass_rate,
    ))
}

pub fn visualization_2d_workflow_bundle(sample_id: &str) -> Option<Visualization2DWorkflowBundle> {
    let (sample, workflow) = visualization_2d_acceptance_sample_contract(sample_id)?;
    let package = visualization_2d_build_sample_package(sample, workflow)?;
    let scene_cache_package = visualization_2d_scene_cache_package(
        &format!("{}_scene_cache", package.package_id),
        &package,
        sample.render_strategy_id,
        0,
    );
    let acceptance_report = visualization_2d_acceptance_report(
        &package,
        sample.peak_render_time_ms,
        sample.regression_pass_rate,
    );
    let mut diagnostics = package.diagnostics.clone();
    diagnostics.extend(scene_cache_package.diagnostics.iter().cloned());
    diagnostics.extend(acceptance_report.diagnostics.iter().cloned());
    diagnostics.push(visualization_2d_diagnostic(
        "HALA_VIS2D_WORKFLOW_BUNDLE_READY",
        "info",
        format!(
            "{} is frozen as a formal 2d scientific visualization workflow bundle",
            workflow.display_name
        ),
        visualization_2d_context(&[
            ("sample_id", sample.sample_id.to_string()),
            ("workflow_id", workflow.workflow_id.to_string()),
            ("reference_profile", workflow.reference_profile.to_string()),
            (
                "integration_targets",
                HALA_VISUALIZATION_2D_INTEGRATION_TARGETS.join(","),
            ),
        ]),
    ));

    Some(Visualization2DWorkflowBundle {
        workflow_id: workflow.workflow_id.to_string(),
        display_name: workflow.display_name.to_string(),
        sample_id: sample.sample_id.to_string(),
        scenario: sample.scenario.to_string(),
        reference_profile: workflow.reference_profile.to_string(),
        result_object_package: package,
        scene_cache_package,
        acceptance_report,
        integration_targets: visualization_2d_text_items(
            &HALA_VISUALIZATION_2D_INTEGRATION_TARGETS,
        ),
        diagnostics,
        status: HALA_OK,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: format!(
            "visualization_result_object_pack/workflow_bundle/{}.{}",
            sample.sample_id, workflow.workflow_id
        ),
    })
}

pub fn visualization_2d_workflow_bundle_names(public_only: bool) -> Vec<String> {
    visualization_2d_acceptance_samples(public_only)
        .into_iter()
        .map(|sample| sample.sample_id.to_string())
        .collect()
}

pub fn visualization_2d_workflow_bundles(public_only: bool) -> Vec<Visualization2DWorkflowBundle> {
    visualization_2d_acceptance_samples(public_only)
        .into_iter()
        .filter_map(|sample| visualization_2d_workflow_bundle(sample.sample_id))
        .collect()
}

pub fn visualization_2d_regression_sample_pack(
    sample_id: &str,
) -> Option<Visualization2DRegressionSamplePack> {
    let sample = visualization_2d_acceptance_sample(sample_id)?;
    let workflow_bundle = visualization_2d_workflow_bundle(sample_id)?;
    let mut diagnostics = workflow_bundle.diagnostics.clone();
    diagnostics.push(visualization_2d_diagnostic(
        "HALA_VIS2D_REGRESSION_SAMPLE_PACK_READY",
        "info",
        "a frozen regression sample pack is ready for workspace, scheduler, and project integration",
        visualization_2d_context(&[
            ("sample_id", sample.sample_id.to_string()),
            ("workflow_id", sample.workflow_id.to_string()),
            ("public", sample.public_example.to_string()),
        ]),
    ));

    Some(Visualization2DRegressionSamplePack {
        pack_id: format!("vis2d_sample_pack.{}", sample.sample_id),
        sample_id: sample.sample_id.to_string(),
        scenario: sample.scenario.to_string(),
        workflow_id: sample.workflow_id.to_string(),
        reference_profile: workflow_bundle.reference_profile.clone(),
        public_example: sample.public_example,
        workflow_bundles: vec![workflow_bundle.clone()],
        result_object_package: workflow_bundle.result_object_package.clone(),
        scene_cache_package: workflow_bundle.scene_cache_package.clone(),
        acceptance_report: workflow_bundle.acceptance_report.clone(),
        diagnostics,
        status: HALA_OK,
        schema_version: HALA_VISUALIZATION_2D_OBJECT_SCHEMA_VERSION,
        version_tag: HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        asset_path: format!(
            "visual_regression_gallery/regression_sample_pack/{}",
            sample.sample_id
        ),
    })
}

pub fn visualization_2d_regression_sample_packs(
    public_only: bool,
) -> Vec<Visualization2DRegressionSamplePack> {
    visualization_2d_acceptance_samples(public_only)
        .into_iter()
        .filter_map(|sample| visualization_2d_regression_sample_pack(sample.sample_id))
        .collect()
}

pub fn visualization_2d_public_workflow_bundle_names() -> Vec<String> {
    visualization_2d_workflow_bundle_names(true)
}

pub fn visualization_2d_public_workflow_bundles() -> Vec<Visualization2DWorkflowBundle> {
    visualization_2d_workflow_bundles(true)
}

pub fn visualization_2d_public_regression_sample_packs() -> Vec<Visualization2DRegressionSamplePack>
{
    visualization_2d_regression_sample_packs(true)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn acceptance_sample_package_and_report_are_queryable() {
        let package = visualization_2d_acceptance_sample_package("vis2d_teaching_sample_case")
            .expect("teaching package should exist");
        let report = visualization_2d_acceptance_sample_report("vis2d_teaching_sample_case")
            .expect("teaching acceptance report should exist");

        assert_eq!(package.chart_object.series.len(), 2);
        assert_eq!(
            package.workspace_targets.len(),
            HALA_VISUALIZATION_2D_INTEGRATION_TARGETS.len()
        );
        assert_eq!(package.axis_config_table.tick_count, 6);
        assert_eq!(report.package_id, package.package_id);
        assert_eq!(report.evaluations.len(), 3);
        assert!(report.passed);
    }

    #[test]
    fn teaching_package_freezes_runtime_alignment_and_versioned_diagnostics() {
        let package = visualization_2d_teaching_sample_package();

        assert_eq!(
            package.chart_object.integration_targets,
            visualization_2d_text_items(&HALA_VISUALIZATION_2D_INTEGRATION_TARGETS)
        );
        assert_eq!(
            package.chart_object.shared_runtime_alignment,
            visualization_2d_text_items(&HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT)
        );
        assert_eq!(
            package.chart_object.diagnostic_tags,
            vec![
                "runtime.error_model".to_string(),
                "runtime.diagnostic_tags".to_string(),
                "array.tensor_sparse_container".to_string(),
            ]
        );
        assert_eq!(
            package.description_card.runtime_alignment,
            visualization_2d_text_items(&HALA_VISUALIZATION_2D_RUNTIME_ALIGNMENT)
        );
        assert_eq!(
            package.chart_object.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            package.description_card.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert!(package.diagnostics.is_empty());
    }

    #[test]
    fn scene_cache_package_freezes_formal_integration_targets() {
        let mut package = visualization_2d_teaching_sample_package();
        package.workspace_targets = vec!["desktop_shell.workspace".to_string()];
        let scene_cache = visualization_2d_scene_cache_package(
            "vis2d_teaching_scene_cache",
            &package,
            "cpu_reference",
            1024,
        );

        assert_eq!(
            scene_cache.integration_targets,
            visualization_2d_text_items(&HALA_VISUALIZATION_2D_INTEGRATION_TARGETS)
        );
    }

    #[test]
    fn diagnostics_propagate_through_scene_cache_acceptance_and_workflow_layers() {
        let package = visualization_2d_teaching_sample_package();
        let scene_cache = visualization_2d_scene_cache_package(
            "vis2d_cuda_scene_cache",
            &package,
            "cuda_preview",
            0,
        );
        let acceptance_report = visualization_2d_acceptance_report(&package, 40.0, 0.5);
        let workflow_bundle = visualization_2d_workflow_bundle("vis2d_teaching_sample_case")
            .expect("workflow bundle should exist");
        let regression_pack = visualization_2d_regression_sample_pack("vis2d_teaching_sample_case")
            .expect("regression pack should exist");

        assert_eq!(scene_cache.diagnostics.len(), 1);
        assert_eq!(
            scene_cache.diagnostics[0].code,
            "HALA_VIS2D_CUDA_STRATEGY_WITHOUT_WORKSPACE"
        );
        assert!(!acceptance_report.passed);
        assert_eq!(acceptance_report.diagnostics.len(), 2);
        assert_eq!(
            acceptance_report.diagnostics[0].code,
            "HALA_VIS2D_ACCEPTANCE_GATE_FAILED"
        );
        assert_eq!(
            workflow_bundle
                .diagnostics
                .last()
                .expect("workflow bundle readiness diagnostic should exist")
                .code,
            "HALA_VIS2D_WORKFLOW_BUNDLE_READY"
        );
        assert_eq!(
            regression_pack
                .diagnostics
                .last()
                .expect("regression pack readiness diagnostic should exist")
                .code,
            "HALA_VIS2D_REGRESSION_SAMPLE_PACK_READY"
        );
    }

    #[test]
    fn workflow_bundle_and_regression_pack_track_sample_contracts() {
        let bundle = visualization_2d_workflow_bundle("vis3d_reproduction_slice_case")
            .expect("reproduction workflow bundle should exist");
        let regression_pack =
            visualization_2d_regression_sample_pack("vis3d_reproduction_slice_case")
                .expect("reproduction regression pack should exist");

        assert_eq!(bundle.sample_id, "vis3d_reproduction_slice_case");
        assert_eq!(
            bundle.scene_cache_package.chart_id,
            bundle.result_object_package.chart_object.chart_id
        );
        assert_eq!(regression_pack.workflow_bundles.len(), 1);
        assert!(regression_pack.public_example);
    }

    #[test]
    fn public_only_filters_internal_validation_samples() {
        let names = visualization_2d_workflow_bundle_names(true);
        let expected = HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
            .iter()
            .map(|sample_id| (*sample_id).to_string())
            .collect::<Vec<_>>();
        let public_packs = visualization_2d_regression_sample_packs(true);

        assert_eq!(names, expected);
        assert_eq!(
            public_packs.len(),
            HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len()
        );
        assert!(!public_packs
            .iter()
            .any(|pack| pack.sample_id == "vis2d_regression_gallery_case"));
    }

    #[test]
    fn frozen_query_helpers_align_with_governance_constants_and_public_filters() {
        let workflow_contracts = visualization_2d_workflow_contracts();
        let stage_deliverables = visualization_2d_stage_deliverables();
        let public_names = visualization_2d_public_workflow_bundle_names();
        let public_bundles = visualization_2d_public_workflow_bundles();
        let public_packs = visualization_2d_public_regression_sample_packs();

        assert_eq!(
            visualization_2d_stage_exit_criteria(),
            &HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA
        );
        assert_eq!(workflow_contracts, &HALA_VISUALIZATION_2D_WORKFLOWS);
        assert_eq!(
            visualization_2d_workflow_contract("render_strategy_and_graphic_configuration"),
            Some(&HALA_VISUALIZATION_2D_WORKFLOWS[2])
        );
        assert_eq!(stage_deliverables, &HALA_VISUALIZATION_2D_STAGE_DELIVERABLES);
        assert_eq!(
            visualization_2d_stage_deliverable("foundation_public_samples"),
            Some(&HALA_VISUALIZATION_2D_STAGE_DELIVERABLES[6])
        );
        assert_eq!(public_names.len(), HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len());
        assert_eq!(public_bundles.len(), HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len());
        assert_eq!(public_packs.len(), HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.len());
        assert_eq!(
            public_names,
            HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
                .iter()
                .map(|sample_id| (*sample_id).to_string())
                .collect::<Vec<_>>()
        );
        assert!(public_bundles.iter().all(|bundle| {
            HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.contains(&bundle.sample_id.as_str())
        }));
        assert!(public_packs.iter().all(|pack| {
            HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS.contains(&pack.sample_id.as_str())
                && pack.public_example
        }));
    }

    #[test]
    fn typed_workspace_foundation_governance_loop_is_closed() {
        let freeze_manifest = visualization_2d_foundation_freeze_manifest();
        let templates = visualization_2d_workspace_templates();
        let chart_template = visualization_2d_workspace_formal_object_template("chart_object")
            .expect("chart template should exist");
        let workflow_template = visualization_2d_workspace_package_template_by_record_kind(
            "visualization_2d_workflow_bundle",
        )
        .expect("workflow bundle template should exist");
        let task_scheduler_route = visualization_2d_whole_machine_route("task_scheduler")
            .expect("task scheduler route should exist");

        assert_eq!(
            freeze_manifest.version_tag,
            HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG
        );
        assert_eq!(
            freeze_manifest.object_type,
            "hala.visualization_2d_foundation_freeze_manifest"
        );
        assert_eq!(
            freeze_manifest.public_sample_ids,
            &HALA_VISUALIZATION_2D_PUBLIC_SAMPLE_IDS
        );
        assert_eq!(
            freeze_manifest.stage_exit_criteria,
            &HALA_VISUALIZATION_2D_STAGE_EXIT_CRITERIA
        );
        assert_eq!(freeze_manifest.external_bridge_count, 0);
        assert!(freeze_manifest
            .formal_governance_assets
            .iter()
            .any(|(key, value)| *key == "workspace_templates"
                && *value == "visualization_2d_workspace_templates"));

        assert_eq!(
            templates.object_type,
            "hala.visualization_2d_workspace_templates"
        );
        assert_eq!(
            templates.workspace_entry_id,
            HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID
        );
        assert_eq!(
            templates.preview_surface.asset_path,
            "visual_regression_gallery/plot_preview.svg"
        );
        assert_eq!(
            chart_template.diagnostic_tags,
            &[
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ]
        );
        assert_eq!(
            workflow_template.template_id,
            "template.workflow_bundle.entry"
        );
        assert_eq!(
            task_scheduler_route.required_diagnostic_tags,
            &[
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
            ]
        );
    }

    #[test]
    fn typed_workspace_foundation_archive_respects_public_filter() {
        let workspace_entry = visualization_2d_workspace_entry(true);
        let surface_records = visualization_2d_workspace_surface_records(true);
        let chart_record = visualization_2d_workspace_surface_record("chart_object", true)
            .expect("chart object record should exist");
        let preview_record = visualization_2d_workspace_surface_record("preview_surface", true)
            .expect("preview surface record should exist");
        let validation_record =
            visualization_2d_workspace_surface_record("template_validation_report", true)
                .expect("template validation surface record should exist");
        let archive_manifest = visualization_2d_workspace_archive_manifest(true);

        assert_eq!(
            chart_record.asset,
            "visualization_result_object_pack/chart_object.json"
        );
        assert_eq!(
            surface_records
                .get("chart_object")
                .expect("chart object surface record should be present"),
            &chart_record
        );
        assert_eq!(
            preview_record.surface_id,
            Some(workspace_entry.preview_surface.surface_id)
        );
        assert_eq!(
            validation_record.asset,
            "validation/template_validation_report.json"
        );
        assert_eq!(chart_record.sample_id, validation_record.sample_id);
        assert_eq!(
            archive_manifest.workspace_surface_sample_id.as_deref(),
            Some("vis2d_teaching_sample_case")
        );
        assert_eq!(
            archive_manifest.archived_sample_ids,
            vec![
                "vis2d_teaching_sample_case".to_string(),
                "vis3d_reproduction_slice_case".to_string(),
            ]
        );
        assert!(!archive_manifest
            .workflow_bundle_assets
            .contains_key("vis2d_regression_gallery_case"));
        assert_eq!(
            archive_manifest
                .workspace_surface_assets
                .get("template_validation_report")
                .map(String::as_str),
            Some("validation/template_validation_report.json")
        );
        assert_eq!(
            archive_manifest
                .governance_assets
                .get("visualization_2d_external_bridge_plan")
                .map(String::as_str),
            Some("assets/visualization_2d_external_bridge_plan.json")
        );
        assert_eq!(
            visualization_2d_workspace_archive_asset(
                "workspace_assets",
                "workspace_records",
                true,
            )
            .as_deref(),
            Some("workspace_records.json")
        );
        assert!(visualization_2d_workspace_archive_assets("unknown_assets", true).is_none());
        assert_eq!(
            surface_records
                .get("preview_surface")
                .expect("preview surface should be present"),
            &preview_record
        );
    }

    #[test]
    fn first_usable_readiness_tracks_bridge_exit_promotion_without_active_blockers() {
        let steps = visualization_2d_phase_progression();
        let report = visualization_2d_first_usable_readiness_report();

        assert_eq!(steps[1].stage, Visualization2DStage::FirstUsableCapability);
        assert_eq!(
            report.target_stage,
            Visualization2DStage::FirstUsableCapability
        );
        assert_eq!(
            report.pending_promotion_capability_ids,
            vec!["external_bridge_exit_plan"]
        );
        assert_eq!(report.external_bridge_count, 0);
        assert!(report.blocking_bridge_ids.is_empty());
        assert_eq!(report.status, "ready");
        assert!(report.blocking_reasons.is_empty());
    }
}
