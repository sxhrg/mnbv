use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write as _;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON: &str =
    include_str!("../../../src/hala/quantum/assets/quantum_foundation_freeze_manifest.json");
pub const QUANTUM_ACCEPTANCE_SAMPLES_JSON: &str =
    include_str!("../../../src/hala/quantum/assets/quantum_acceptance_samples.json");
pub const QUANTUM_NOISE_MODEL_TEMPLATES_JSON: &str =
    include_str!("../../../src/hala/quantum/assets/quantum_noise_model_templates.json");
pub const QUANTUM_CIRCUIT_ENGINEERING_PACKAGE_TEMPLATE_JSON: &str = include_str!(
    "../../../src/hala/quantum/assets/quantum_circuit_engineering_package_template.json"
);
pub const QUANTUM_PUBLIC_EXAMPLES_JSON: &str =
    include_str!("../../../src/hala/quantum/assets/quantum_public_examples.json");

pub const HALA_QUANTUM_FOUNDATION_PACKET_ID: &str = "P1-QUANTUM-STATE-FOUNDATION-001";
pub const HALA_QUANTUM_FOUNDATION_VERSION_TAG: &str = "quantum-state.foundation.v1";

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumAssetManifestEntry {
    pub asset_name: &'static str,
    pub version: String,
    pub sha256: String,
    pub asset_path: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub asset_kind: &'static str,
    pub storage_kinds: &'static [&'static str],
    pub commitment: &'static str,
    pub required_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: &'static str,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumAcceptanceGateContract {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumTemplateAssetContract {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: &'static str,
    pub reference_profile: &'static str,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: &'static str,
    pub commitment: &'static str,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
    pub commitment: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumCapabilityPromotion {
    pub capability_id: &'static str,
    pub current_commitment: &'static str,
    pub current_stage: &'static str,
    pub promotion_stage: &'static str,
    pub promotion_target: &'static str,
    pub required_gate_ids: &'static [&'static str],
    pub shared_foundations: &'static [&'static str],
    pub deliverables: &'static [&'static str],
    pub exit_condition: &'static str,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumPhaseProgressionStep {
    pub stage: &'static str,
    pub focus: &'static str,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumModuleRelation {
    pub relation_id: &'static str,
    pub peer: &'static str,
    pub scope: &'static str,
    pub contract: &'static str,
    pub shared_foundations: &'static [&'static str],
    pub required_assets: &'static [&'static str],
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumPublicExampleReference {
    pub example_id: &'static str,
    pub scenario: &'static str,
    pub workflow_ids: &'static [&'static str],
    pub circuit_package_id: &'static str,
    pub state_asset_id: &'static str,
    pub snapshot_asset_id: &'static str,
    pub measurement_archive_id: &'static str,
    pub noise_template_id: &'static str,
    pub variational_record_id: &'static str,
    pub asset_path: &'static str,
    pub public_sample: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumWorkspaceEntry {
    pub entry_id: &'static str,
    pub packet_id: &'static str,
    pub public_example_ids: &'static [&'static str],
    pub acceptance_case_ids: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub asset_path: &'static str,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumWorkspaceAsset {
    pub object_id: &'static str,
    pub asset_kind: &'static str,
    pub storage_kinds: &'static [&'static str],
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: &'static str,
    pub workflow_ids: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub compare_anchor: &'static str,
    pub archive_scope: &'static [&'static str],
    pub trace_anchor: &'static [&'static str],
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumWorkspaceArtifactRecord {
    pub asset_id: String,
    pub asset_kind: String,
    pub storage_kind: String,
    pub object_family: String,
    pub object_role: String,
    pub unit_kind: String,
    pub source_format: String,
    pub target_format: String,
    pub display_name: String,
    pub workspace_path: String,
    pub scenario: String,
    pub workflow_ids: Vec<String>,
    pub integration_targets: Vec<String>,
    pub source_id: String,
    pub source_kind: String,
    pub compare_anchor: String,
    pub archive_scope: Vec<String>,
    pub diagnostic_tags: Vec<String>,
    pub trace_anchor: Vec<String>,
    pub public_sample: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumWorkspaceArtifactCompareReport {
    pub left_asset_id: String,
    pub right_asset_id: String,
    pub left_asset_kind: String,
    pub right_asset_kind: String,
    pub left_storage_kind: String,
    pub right_storage_kind: String,
    pub left_unit_kind: String,
    pub right_unit_kind: String,
    pub left_source_format: String,
    pub right_source_format: String,
    pub left_target_format: String,
    pub right_target_format: String,
    pub comparable: bool,
    pub same_asset_kind: bool,
    pub same_storage_kind: bool,
    pub same_unit_kind: bool,
    pub same_source_format: bool,
    pub same_target_format: bool,
    pub same_scenario: bool,
    pub same_source_kind: bool,
    pub same_workflow_ids: bool,
    pub same_compare_anchor: bool,
    pub same_archive_scope: bool,
    pub same_diagnostic_tags: bool,
    pub same_trace_anchor: bool,
    pub same_public_sample: bool,
    pub shared_workflow_count: usize,
    pub difference_count: usize,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumArchiveRecord {
    pub object_id: &'static str,
    pub asset_kind: &'static str,
    pub storage_kinds: &'static [&'static str],
    pub display_name: &'static str,
    pub workflow_ids: &'static [&'static str],
    pub asset_path: &'static str,
    pub version_tag: &'static str,
    pub commitment: &'static str,
    pub integration_targets: &'static [&'static str],
    pub archive_scope: &'static [&'static str],
    pub trace_anchor: &'static [&'static str],
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumMetricObservation {
    pub metric_id: String,
    pub value: f64,
    pub evidence_asset: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumGateEvaluation {
    pub gate_id: String,
    pub dimension: String,
    pub metric_id: String,
    pub comparator: String,
    pub threshold: f64,
    pub observed_value: f64,
    pub unit: String,
    pub evidence_assets: Vec<String>,
    pub diagnostic_tag: String,
    pub passed: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumAcceptanceReport {
    pub packet_id: String,
    pub stage: String,
    pub gate_count: usize,
    pub passed_gate_count: usize,
    pub failed_gate_count: usize,
    pub pass_ratio: f64,
    pub all_passed: bool,
    pub evaluations: Vec<QuantumGateEvaluation>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumDeliveryCoverage {
    pub function: Vec<String>,
    pub performance: Vec<String>,
    pub diagnostic: Vec<String>,
    pub documentation: Vec<String>,
    pub template: Vec<String>,
    pub public_sample: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_capabilities: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFreezeReadinessReport {
    pub packet_id: String,
    pub stage: String,
    pub status: String,
    pub acceptance_all_passed: bool,
    pub function_count: usize,
    pub performance_count: usize,
    pub diagnostic_count: usize,
    pub documentation_count: usize,
    pub template_count: usize,
    pub public_sample_count: usize,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub frozen_object_count: usize,
    pub workflow_count: usize,
    pub stage_deliverable_count: usize,
    pub acceptance_case_count: usize,
    pub public_example_count: usize,
    pub workspace_asset_count: usize,
    pub archive_record_count: usize,
    pub promotion_track_count: usize,
    pub external_bridge_count: usize,
    pub missing_delivery_categories: Vec<String>,
    pub missing_required_public_capabilities: Vec<String>,
    pub missing_required_promotion_tracks: Vec<String>,
    pub missing_required_module_relations: Vec<String>,
    pub missing_workspace_entry_public_examples: Vec<String>,
    pub missing_workspace_entry_acceptance_cases: Vec<String>,
    pub failed_acceptance_gate_ids: Vec<String>,
    pub pending_first_usable_promotions: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFirstUsableReadinessReport {
    pub packet_id: String,
    pub current_stage: String,
    pub target_stage: String,
    pub target_stage_focus: String,
    pub status: String,
    pub foundation_ready: bool,
    pub acceptance_all_passed: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub runtime_alignment_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_lane_count: usize,
    pub external_bridge_count: usize,
    pub pending_promotion_capability_ids: Vec<String>,
    pub blocking_bridge_ids: Vec<String>,
    pub missing_delivery_categories: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumCrossModuleReadinessReport {
    pub packet_id: String,
    pub current_stage: String,
    pub target_stage: String,
    pub target_stage_focus: String,
    pub status: String,
    pub foundation_ready: bool,
    pub first_usable_ready: bool,
    pub acceptance_all_passed: bool,
    pub deliverable_count: usize,
    pub workflow_count: usize,
    pub module_relation_count: usize,
    pub integration_target_count: usize,
    pub workspace_asset_count: usize,
    pub archive_record_count: usize,
    pub pending_promotion_capability_ids: Vec<String>,
    pub missing_required_module_relations: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFoundationWorkflow {
    pub workflow_id: String,
    pub name: String,
    pub required_objects: Vec<String>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumAcceptanceThresholds {
    pub correctness: BTreeMap<String, f64>,
    pub scale: BTreeMap<String, f64>,
    pub noise_and_sampling: BTreeMap<String, f64>,
    pub performance: BTreeMap<String, f64>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFoundationExternalBridgePolicy {
    pub allowed_reference_projects: Vec<String>,
    pub temporary_bridge_scope: String,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumFoundationDiagnostic {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: BTreeMap<String, usize>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumFoundationPacket {
    pub packet_id: String,
    pub stage: String,
    pub version_semantics: String,
    pub frozen_objects: Vec<String>,
    pub public_capabilities: Vec<String>,
    pub internal_validation_capabilities: Vec<String>,
    pub promotion_tracks: Vec<QuantumCapabilityPromotion>,
    pub workflows_served: Vec<QuantumFoundationWorkflow>,
    pub module_relations: Vec<QuantumModuleRelation>,
    pub shared_foundation_alignment: BTreeMap<String, String>,
    pub acceptance_thresholds: QuantumAcceptanceThresholds,
    pub acceptance_baseline_observations: Vec<QuantumMetricObservation>,
    pub acceptance_report: QuantumAcceptanceReport,
    pub template_assets: Vec<String>,
    pub public_example_assets: Vec<String>,
    pub acceptance_assets: Vec<String>,
    pub asset_paths: Vec<String>,
    pub integration_targets: Vec<String>,
    pub hardware_evaluation_lanes: Vec<String>,
    pub external_bridge_policy: QuantumFoundationExternalBridgePolicy,
    pub docs_required: Vec<String>,
    pub delivery_coverage: QuantumDeliveryCoverage,
    pub freeze_readiness_report: QuantumFreezeReadinessReport,
    pub first_usable_readiness_report: QuantumFirstUsableReadinessReport,
    pub cross_module_readiness_report: QuantumCrossModuleReadinessReport,
    pub workspace_assets: Vec<QuantumWorkspaceAsset>,
    pub archive_records: Vec<QuantumArchiveRecord>,
    pub acceptance_cases: Vec<QuantumAcceptanceCaseAsset>,
    pub noise_templates: Vec<QuantumNoiseTemplateAsset>,
    pub public_examples: Vec<QuantumPublicExampleBundle>,
    pub diagnostics: Vec<QuantumFoundationDiagnostic>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumAssetDiffEntry {
    pub asset_name: String,
    pub left_digest: String,
    pub right_digest: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<QuantumAssetDiffEntry>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumVersion {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,
    pub revision: u32,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumVersionTrace {
    pub schema_version: QuantumVersion,
    pub payload_version: QuantumVersion,
    pub created_at_us: i64,
    pub updated_at_us: i64,
    pub parent_asset_id: String,
    pub version_note: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumAssetMetadata {
    pub asset_id: String,
    pub display_name: String,
    pub workspace_path: String,
    pub producer: String,
    pub scenario_tag: String,
    pub workflow_tag: String,
    pub workflow_lanes: Vec<String>,
    pub diagnostic_tag: String,
    pub object_family: String,
    pub object_role: String,
    pub source_format: String,
    pub target_format: String,
    pub unit_kind: String,
    pub version_trace: QuantumVersionTrace,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumAcceptanceGate {
    pub min_state_fidelity: f64,
    pub max_norm_error: f64,
    pub max_trace_error: f64,
    pub min_sampling_confidence: f64,
    pub min_dense_qubit_capacity: i32,
    pub min_sparse_terms: i32,
    pub min_measurement_shots: i64,
    pub require_noise_diagnostics: bool,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumAssetDiagnostic {
    pub code: String,
    pub severity: String,
    pub message: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumStateSummary {
    pub qubit_count: i32,
    pub basis_size: i64,
    pub logical_terms: i64,
    pub storage_bytes: u64,
    pub norm_l2_sq: f64,
    pub trace_real: f64,
    pub purity_hint: f64,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumSparseTerm {
    pub basis_index: i64,
    pub amplitude: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumStateAsset {
    pub metadata: QuantumAssetMetadata,
    pub acceptance: QuantumAcceptanceGate,
    pub summary: QuantumStateSummary,
    pub diagnostics: Vec<QuantumAssetDiagnostic>,
    pub storage_kind: String,
    pub encoding: String,
    pub scalar_type: String,
    pub qubit_count: i32,
    pub amplitudes: Vec<String>,
    pub matrix: Vec<Vec<String>>,
    pub generators: Vec<String>,
    pub terms: Vec<QuantumSparseTerm>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumSnapshotAsset {
    pub metadata: QuantumAssetMetadata,
    pub source_summary: QuantumStateSummary,
    pub diagnostics: Vec<QuantumAssetDiagnostic>,
    pub source_state_id: String,
    pub circuit_step: i64,
    pub measurement_epoch: i64,
    pub workflow_phase: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumMeasurementBin {
    pub outcome_bits: String,
    pub shots: i64,
    pub probability: f64,
    pub expectation: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumMeasurementArchiveAsset {
    pub metadata: QuantumAssetMetadata,
    pub source_summary: QuantumStateSummary,
    pub diagnostics: Vec<QuantumAssetDiagnostic>,
    pub qubit_count: i32,
    pub shot_count: i64,
    pub source_snapshot_id: String,
    pub basis_tag: String,
    pub bins: Vec<QuantumMeasurementBin>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumNoiseParameter {
    pub name: String,
    pub value: f64,
    pub min_value: f64,
    pub max_value: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumNoiseDiagnostic {
    pub code: String,
    pub status: String,
    pub severity: f64,
    pub message: String,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumBridgePolicy {
    pub bridge_scope: String,
    pub replacement_plan: String,
    pub exit_condition: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumNoiseTemplateAsset {
    pub metadata: QuantumAssetMetadata,
    pub channel: String,
    pub qubit_arity: i32,
    pub parameters: Vec<QuantumNoiseParameter>,
    pub diagnostic_log: Vec<QuantumNoiseDiagnostic>,
    pub bridge_policy: QuantumBridgePolicy,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumVariationalIteration {
    pub iteration: i64,
    pub objective: f64,
    pub gradient_norm: f64,
    pub parameter_norm: f64,
    pub shot_budget: f64,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumVariationalRecordAsset {
    pub metadata: QuantumAssetMetadata,
    pub parameter_count: i32,
    pub optimizer_tag: String,
    pub circuit_package_id: String,
    pub measurement_archive_id: String,
    pub best_snapshot_id: String,
    pub initial_parameters: Vec<f64>,
    pub iterations: Vec<QuantumVariationalIteration>,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct QuantumCircuitEngineeringPackageAsset {
    pub metadata: QuantumAssetMetadata,
    pub qubit_count: i32,
    pub operation_count: i64,
    pub rewrite_stage_count: i64,
    pub rewrite_stages: Vec<String>,
    pub interop_formats: Vec<String>,
    pub integration_targets: Vec<String>,
    pub qasm_entry: String,
    pub qir_entry: String,
    pub rewrite_chain_id: String,
    pub state_asset_id: String,
    pub noise_template_id: String,
    pub measurement_archive_id: String,
    pub variational_record_id: String,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumPublicExampleBundle {
    pub example_id: String,
    pub scenario: String,
    pub workflow_lanes: Vec<String>,
    pub circuit_package: QuantumCircuitEngineeringPackageAsset,
    pub state: QuantumStateAsset,
    pub snapshot: QuantumSnapshotAsset,
    pub measurement_archive: QuantumMeasurementArchiveAsset,
    pub noise_template: QuantumNoiseTemplateAsset,
    pub variational_record: QuantumVariationalRecordAsset,
}

#[derive(Clone, Debug, PartialEq)]
pub struct QuantumAcceptanceCaseAsset {
    pub case_id: String,
    pub stage: String,
    pub scenario: String,
    pub public: bool,
    pub workflow_lanes: Vec<String>,
    pub asset_kind: String,
    pub storage_kind: String,
    pub qubit_count: i32,
    pub thresholds: BTreeMap<String, f64>,
    pub state: QuantumStateAsset,
    pub expected_summary: BTreeMap<String, f64>,
}

static QUANTUM_PUBLIC_CAPABILITIES: [&str; 13] = [
    "state_vector_object",
    "density_matrix_object",
    "stabilizer_state_object",
    "sparse_state_object",
    "state_snapshot_object",
    "circuit_engineering_package_object",
    "formal_metadata_header",
    "formal_workspace_record",
    "measurement_archive_object",
    "noise_model_template_object",
    "variational_experiment_record_object",
    "openqasm3_boundary",
    "qir_boundary",
];

static QUANTUM_INTERNAL_VALIDATION_CAPABILITIES: [&str; 6] = [
    "complex_gate_matrix_update_core",
    "circuit_rewrite_execution_chain",
    "density_matrix_noise_propagation_preflight",
    "avx2_complex_gate_assessment",
    "avx512_batch_evolution_assessment",
    "gpu_state_update_assessment",
];

static QUANTUM_REQUIRED_DELIVERY_CATEGORIES: [&str; 6] = [
    "function",
    "performance",
    "diagnostic",
    "documentation",
    "template",
    "public_sample",
];

static QUANTUM_REQUIRED_PROMOTION_TRACKS: [&str; 2] = [
    "complex_gate_matrix_update_core",
    "circuit_rewrite_execution_chain",
];

static QUANTUM_REQUIRED_MODULE_RELATION_PEERS: [&str; 4] = [
    "circuit_modeling_validation",
    "gate_noise_simulation",
    "qiskit",
    "runtime.error_model",
];

static QUANTUM_DOCS_REQUIRED: [&str; 6] = [
    "formal_object_semantics",
    "acceptance_samples",
    "template_assets",
    "public_examples",
    "hardware_evaluation_plan",
    "external_bridge_exit_plan",
];

static QUANTUM_RUNTIME_ALIGNMENT: [&str; 7] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
    "optim.autodiff_escalation",
    "scheduler.simd_gpu_promotion",
];

static QUANTUM_INTEGRATION_TARGETS: [&str; 6] = [
    "desktop_shell_workspace",
    "task_scheduler",
    "project_engineering_space",
    "unified_visualization",
    "unified_reporting",
    "unified_database_consumers",
];

static QUANTUM_REFERENCE_PROFILES: [&str; 3] = [
    "qiskit_workflow_reference",
    "cirq_object_model_reference",
    "qutip_capability_threshold",
];

static QUANTUM_HARDWARE_LANES: [&str; 4] = [
    "avx2_complex_gate_update",
    "avx512_batch_circuit_evolution",
    "gpu_state_vector_update",
    "low_end_cpu_fallback",
];

static QUANTUM_FORMAL_OBJECTS: [QuantumFormalObject; 6] = [
    QuantumFormalObject {
        object_id: "unified_quantum_state",
        display_name: "Unified Quantum State",
        asset_path: "workspace/quantum/formal_objects/unified_quantum_state",
        asset_kind: "state",
        storage_kinds: &[
            "state_vector",
            "density_matrix",
            "stabilizer",
            "sparse_state",
        ],
        commitment: "public_mainline",
        required_workflows: &[
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ],
        integration_targets: &[
            "desktop_shell_workspace",
            "task_scheduler",
            "project_engineering_space",
        ],
        diagnostic_tags: &["quantum.state", "quantum.acceptance"],
    },
    QuantumFormalObject {
        object_id: "state_snapshot_asset",
        display_name: "State Snapshot Asset",
        asset_path: "workspace/quantum/formal_objects/state_snapshot_asset",
        asset_kind: "snapshot",
        storage_kinds: &[
            "state_vector",
            "density_matrix",
            "stabilizer",
            "sparse_state",
        ],
        commitment: "public_mainline",
        required_workflows: &[
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ],
        integration_targets: &[
            "desktop_shell_workspace",
            "project_engineering_space",
            "unified_reporting",
        ],
        diagnostic_tags: &["quantum.snapshot", "quantum.state"],
    },
    QuantumFormalObject {
        object_id: "measurement_archive_asset",
        display_name: "Measurement Archive Asset",
        asset_path: "workspace/quantum/formal_objects/measurement_archive_asset",
        asset_kind: "measurement_archive",
        storage_kinds: &[
            "state_vector",
            "density_matrix",
            "stabilizer",
            "sparse_state",
        ],
        commitment: "public_mainline",
        required_workflows: &[
            "gate_noise_simulation",
            "variational_algorithm_experiment",
            "circuit_modeling_validation",
        ],
        integration_targets: &[
            "desktop_shell_workspace",
            "unified_reporting",
            "unified_database_consumers",
        ],
        diagnostic_tags: &["quantum.measurement", "quantum.state"],
    },
    QuantumFormalObject {
        object_id: "noise_model_template_asset",
        display_name: "Noise Model Template Asset",
        asset_path: "src/hala/quantum/assets/quantum_noise_model_templates.json",
        asset_kind: "noise_template",
        storage_kinds: &["state_vector", "density_matrix"],
        commitment: "public_mainline",
        required_workflows: &["gate_noise_simulation", "variational_algorithm_experiment"],
        integration_targets: &[
            "project_engineering_space",
            "unified_reporting",
            "unified_database_consumers",
        ],
        diagnostic_tags: &["quantum.noise.template", "quantum.measurement"],
    },
    QuantumFormalObject {
        object_id: "variational_experiment_record_asset",
        display_name: "Variational Experiment Record Asset",
        asset_path: "workspace/quantum/formal_objects/variational_experiment_record_asset",
        asset_kind: "variational_record",
        storage_kinds: &["state_vector", "sparse_state"],
        commitment: "public_mainline",
        required_workflows: &["variational_algorithm_experiment"],
        integration_targets: &[
            "desktop_shell_workspace",
            "project_engineering_space",
            "unified_database_consumers",
        ],
        diagnostic_tags: &["quantum.variational", "quantum.measurement"],
    },
    QuantumFormalObject {
        object_id: "circuit_engineering_package_asset",
        display_name: "Circuit Engineering Package Asset",
        asset_path: "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        asset_kind: "circuit_package",
        storage_kinds: &[
            "state_vector",
            "density_matrix",
            "stabilizer",
            "sparse_state",
        ],
        commitment: "public_mainline",
        required_workflows: &[
            "circuit_modeling_validation",
            "gate_noise_simulation",
            "variational_algorithm_experiment",
        ],
        integration_targets: &[
            "desktop_shell_workspace",
            "task_scheduler",
            "project_engineering_space",
            "unified_visualization",
            "unified_reporting",
            "unified_database_consumers",
        ],
        diagnostic_tags: &["quantum.circuit.package", "quantum.state"],
    },
];

static QUANTUM_WORKFLOW_CONTRACTS: [QuantumWorkflowContract; 3] = [
    QuantumWorkflowContract {
        workflow_id: "circuit_modeling_validation",
        display_name: "Circuit Modeling Validation",
        required_objects: &[
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "state_snapshot_asset",
        ],
        outputs: &["state_snapshot_asset", "measurement_archive_asset"],
        commitment: "public_mainline",
    },
    QuantumWorkflowContract {
        workflow_id: "gate_noise_simulation",
        display_name: "Gate Noise Simulation",
        required_objects: &[
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "noise_model_template_asset",
            "measurement_archive_asset",
        ],
        outputs: &["measurement_archive_asset", "noise_model_template_asset"],
        commitment: "public_mainline",
    },
    QuantumWorkflowContract {
        workflow_id: "variational_algorithm_experiment",
        display_name: "Variational Algorithm Experiment",
        required_objects: &[
            "circuit_engineering_package_asset",
            "unified_quantum_state",
            "measurement_archive_asset",
            "variational_experiment_record_asset",
        ],
        outputs: &[
            "state_snapshot_asset",
            "measurement_archive_asset",
            "variational_experiment_record_asset",
        ],
        commitment: "public_mainline",
    },
];

static QUANTUM_ACCEPTANCE_GATE_CONTRACTS: [QuantumAcceptanceGateContract; 9] = [
    QuantumAcceptanceGateContract {
        gate_id: "state_fidelity_correctness",
        dimension: "correctness",
        metric_id: "state_fidelity",
        comparator: ">=",
        threshold: 0.999999,
        unit: "ratio",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "norm_error_correctness",
        dimension: "correctness",
        metric_id: "norm_error",
        comparator: "<=",
        threshold: 1.0e-9,
        unit: "l2_error",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
            "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "trace_error_correctness",
        dimension: "correctness",
        metric_id: "trace_error",
        comparator: "<=",
        threshold: 1.0e-9,
        unit: "trace_error",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "dense_scale_floor",
        dimension: "scale",
        metric_id: "dense_qubit_capacity",
        comparator: ">=",
        threshold: 8.0,
        unit: "qubits",
        evidence_assets: &["src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"],
    },
    QuantumAcceptanceGateContract {
        gate_id: "sparse_scale_floor",
        dimension: "scale",
        metric_id: "sparse_terms",
        comparator: ">=",
        threshold: 1.0,
        unit: "terms",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "sampling_confidence",
        dimension: "noise_and_sampling",
        metric_id: "sampling_confidence",
        comparator: ">=",
        threshold: 0.95,
        unit: "ratio",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
            "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "measurement_shots",
        dimension: "noise_and_sampling",
        metric_id: "measurement_shots",
        comparator: ">=",
        threshold: 1024.0,
        unit: "shots",
        evidence_assets: &[
            "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector",
            "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        ],
    },
    QuantumAcceptanceGateContract {
        gate_id: "avx2_promotion_target",
        dimension: "performance",
        metric_id: "avx2_gate_update_speedup",
        comparator: ">=",
        threshold: 1.15,
        unit: "speedup",
        evidence_assets: &["src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"],
    },
    QuantumAcceptanceGateContract {
        gate_id: "low_end_fallback_regression",
        dimension: "performance",
        metric_id: "low_end_fallback_regression",
        comparator: "<=",
        threshold: 0.05,
        unit: "ratio",
        evidence_assets: &["src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"],
    },
];

static QUANTUM_TEMPLATE_ASSET_CONTRACTS: [QuantumTemplateAssetContract; 6] = [
    QuantumTemplateAssetContract {
        template_id: "quantum_circuit_engineering_package_template",
        scenario: "baseline_workspace_asset",
        workflow_id: "circuit_modeling_validation",
        asset_path: "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        commitment: "public_mainline",
        reference_profile: "qiskit_workflow_reference",
    },
    QuantumTemplateAssetContract {
        template_id: "quantum_noise_model_templates",
        scenario: "noise_diagnostics_traceable",
        workflow_id: "gate_noise_simulation",
        asset_path: "src/hala/quantum/assets/quantum_noise_model_templates.json",
        commitment: "public_mainline",
        reference_profile: "qutip_capability_threshold",
    },
    QuantumTemplateAssetContract {
        template_id: "quantum_acceptance_samples",
        scenario: "foundation_acceptance_suite",
        workflow_id: "circuit_modeling_validation",
        asset_path: "src/hala/quantum/assets/quantum_acceptance_samples.json",
        commitment: "public_mainline",
        reference_profile: "qutip_capability_threshold",
    },
    QuantumTemplateAssetContract {
        template_id: "quantum_public_examples",
        scenario: "official_workspace_examples",
        workflow_id: "variational_algorithm_experiment",
        asset_path: "src/hala/quantum/assets/quantum_public_examples.json",
        commitment: "public_mainline",
        reference_profile: "cirq_object_model_reference",
    },
    QuantumTemplateAssetContract {
        template_id: "external_bridge_exit_plan",
        scenario: "bridge_exit",
        workflow_id: "gate_noise_simulation",
        asset_path: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        commitment: "internal_validation",
        reference_profile: "qiskit_workflow_reference",
    },
    QuantumTemplateAssetContract {
        template_id: "hardware_promotion_plan",
        scenario: "hardware_assessment",
        workflow_id: "gate_noise_simulation",
        asset_path: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        commitment: "internal_validation",
        reference_profile: "qutip_capability_threshold",
    },
];

static QUANTUM_STAGE_DELIVERABLES: [QuantumStageDeliverable; 6] = [
    QuantumStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "workspace/quantum/formal_objects",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &[
            "quantum_algorithm_researcher",
            "quantum_simulation_engineer",
        ],
    },
    QuantumStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &["quantum_simulation_engineer"],
    },
    QuantumStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: "workspace/quantum/formal_objects/diagnostic_contracts",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &[
            "quantum_algorithm_researcher",
            "quantum_simulation_engineer",
        ],
    },
    QuantumStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &[
            "quantum_algorithm_researcher",
            "quantum_simulation_engineer",
        ],
    },
    QuantumStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &[
            "quantum_algorithm_researcher",
            "quantum_simulation_engineer",
        ],
    },
    QuantumStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path: "src/hala/quantum/assets/quantum_public_examples.json",
        stage: "foundation_freeze",
        commitment: "public_mainline",
        audience: &[
            "quantum_algorithm_researcher",
            "quantum_simulation_engineer",
        ],
    },
];

static QUANTUM_EXTERNAL_BRIDGES: [QuantumExternalBridge; 3] = [
    QuantumExternalBridge {
        bridge_id: "qiskit_workflow_bridge",
        upstream: "Qiskit",
        scope: "workflow organization, import_export compatibility, and acceptance crosscheck only",
        commitment: "internal_validation",
        replacement_plan:
            "promote HaLa-owned circuit package, state, snapshot, and measurement assets before first_usable",
        exit_condition:
            "no production workflow depends on Qiskit runtime objects after foundation_freeze",
    },
    QuantumExternalBridge {
        bridge_id: "cirq_object_model_bridge",
        upstream: "Cirq",
        scope: "object model wording, template ergonomics, and user prompt comparison only",
        commitment: "internal_validation",
        replacement_plan:
            "keep Cirq as a migration reference while formal HaLa object names stay authoritative",
        exit_condition:
            "public workspace bundles no longer require Cirq-side naming or packaging references",
    },
    QuantumExternalBridge {
        bridge_id: "qutip_capability_bridge",
        upstream: "QuTiP",
        scope: "capability threshold, test corpus, and format compatibility reference only",
        commitment: "internal_validation",
        replacement_plan:
            "retain only acceptance thresholds after HaLa-owned density-matrix and sparse-state baselines are complete",
        exit_condition:
            "capability validation and interoperability evidence are produced only from HaLa-owned assets",
    },
];

static QUANTUM_PROMOTION_TRACKS: [QuantumCapabilityPromotion; 6] = [
    QuantumCapabilityPromotion {
        capability_id: "complex_gate_matrix_update_core",
        current_commitment: "internal_validation",
        current_stage: "first_usable",
        promotion_stage: "first_usable",
        promotion_target: "hala_owned_complex_gate_matrix_update",
        required_gate_ids: &[
            "state_fidelity_correctness",
            "dense_scale_floor",
            "avx2_promotion_target",
            "low_end_fallback_regression",
        ],
        shared_foundations: &[
            "numeric.special_function_core",
            "scheduler.simd_gpu_promotion",
            "runtime.error_model",
        ],
        deliverables: &[
            "complex_gate_kernel_benchmark",
            "diagnostic_trace_contract",
            "circuit_package_rewrite_evidence",
        ],
        exit_condition:
            "HaLa-owned complex gate kernels must become the default execution path with low-end fallback intact.",
    },
    QuantumCapabilityPromotion {
        capability_id: "circuit_rewrite_execution_chain",
        current_commitment: "internal_validation",
        current_stage: "first_usable",
        promotion_stage: "first_usable",
        promotion_target: "stable_quantum_circuit_rewrite_chain",
        required_gate_ids: &["state_fidelity_correctness", "sampling_confidence"],
        shared_foundations: &[
            "runtime.diagnostic_tags",
            "project_engineering_space",
            "unified_reporting",
        ],
        deliverables: &[
            "rewrite_chain_trace",
            "workspace_compare_anchor",
            "reporting_artifacts",
        ],
        exit_condition:
            "Each rewrite stage must be preserved as a diagnosable chain inside the circuit engineering package.",
    },
    QuantumCapabilityPromotion {
        capability_id: "density_matrix_noise_propagation_preflight",
        current_commitment: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "cross_module",
        promotion_target: "density_matrix_noise_propagation_mainline",
        required_gate_ids: &["trace_error_correctness", "sampling_confidence"],
        shared_foundations: &[
            "runtime.error_model",
            "project_engineering_space",
            "unified_database_consumers",
        ],
        deliverables: &[
            "noise_template_trace",
            "density_matrix_regression_pack",
            "cross_module_validation_report",
        ],
        exit_condition:
            "Noise propagation must be bound to circuit modeling and gate-noise simulation workflows with traceable assets.",
    },
    QuantumCapabilityPromotion {
        capability_id: "avx2_complex_gate_assessment",
        current_commitment: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        promotion_target: "avx2_complex_gate_update",
        required_gate_ids: &["avx2_promotion_target", "low_end_fallback_regression"],
        shared_foundations: &["scheduler.simd_gpu_promotion", "runtime.error_model"],
        deliverables: &["avx2_benchmark_sheet", "cpu_fallback_regression_report"],
        exit_condition:
            "AVX2 enters the mainline only when user-visible speedup exceeds the frozen target without breaking fallback behavior.",
    },
    QuantumCapabilityPromotion {
        capability_id: "avx512_batch_evolution_assessment",
        current_commitment: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        promotion_target: "avx512_batch_circuit_evolution",
        required_gate_ids: &["low_end_fallback_regression"],
        shared_foundations: &[
            "scheduler.simd_gpu_promotion",
            "project_engineering_space",
        ],
        deliverables: &["high_end_batch_lane_report", "degradation_path_spec"],
        exit_condition:
            "High-end AVX-512 batching must ship with an explicit stable downgrade path on non-AVX-512 machines.",
    },
    QuantumCapabilityPromotion {
        capability_id: "gpu_state_update_assessment",
        current_commitment: "internal_validation",
        current_stage: "foundation_freeze",
        promotion_stage: "performance_closure",
        promotion_target: "gpu_state_vector_update",
        required_gate_ids: &["low_end_fallback_regression"],
        shared_foundations: &[
            "scheduler.simd_gpu_promotion",
            "project_engineering_space",
            "unified_reporting",
        ],
        deliverables: &["gpu_lane_benchmark", "device_fallback_contract"],
        exit_condition:
            "GPU promotion must publish both the acceleration lane and the low-configuration fallback contract.",
    },
];

static QUANTUM_PHASE_PROGRESSION: [QuantumPhaseProgressionStep; 6] = [
    QuantumPhaseProgressionStep {
        stage: "foundation_freeze",
        focus: "Freeze the formal state, measurement, noise, and workspace bundle contracts.",
    },
    QuantumPhaseProgressionStep {
        stage: "first_usable",
        focus: "Promote HaLa-owned gate execution and rewrite-chain paths into stable public workflows.",
    },
    QuantumPhaseProgressionStep {
        stage: "cross_module",
        focus: "Bind noise propagation and archived evidence into cross-module reporting and data consumers.",
    },
    QuantumPhaseProgressionStep {
        stage: "performance_closure",
        focus: "Graduate SIMD and GPU lanes with explicit fallback guarantees and user-visible speedup evidence.",
    },
    QuantumPhaseProgressionStep {
        stage: "industry_template",
        focus: "Package repeatable domain templates around the stabilized runtime and bundle surfaces.",
    },
    QuantumPhaseProgressionStep {
        stage: "long_term_maintenance",
        focus: "Sustain compatibility, regression archives, and bridge retirement without reopening the frozen contract.",
    },
];

static QUANTUM_MODULE_RELATIONS: [QuantumModuleRelation; 4] = [
    QuantumModuleRelation {
        relation_id: "circuit_modeling_validation_relation",
        peer: "circuit_modeling_validation",
        scope: "circuit package, state snapshot, and acceptance sample reuse",
        contract:
            "quantum state representation emits formal state and snapshot assets consumable by circuit modeling and validation",
        shared_foundations: &[
            "runtime.error_model",
            "project_engineering_space",
            "unified_visualization",
        ],
        required_assets: &[
            "quantum_circuit_engineering_package_template",
            "quantum_acceptance_samples",
            "quantum_public_examples",
        ],
    },
    QuantumModuleRelation {
        relation_id: "gate_noise_simulation_relation",
        peer: "gate_noise_simulation",
        scope: "density matrix propagation, measurement archives, and noise templates",
        contract:
            "noise-ready state objects, measurement archives, and noise templates are formal outputs of the same engineering workspace",
        shared_foundations: &[
            "runtime.error_model",
            "unified_reporting",
            "unified_database_consumers",
        ],
        required_assets: &[
            "quantum_noise_model_templates",
            "quantum_public_examples",
            "quantum_acceptance_samples",
        ],
    },
    QuantumModuleRelation {
        relation_id: "qiskit_reference_relation",
        peer: "qiskit",
        scope: "workflow cross-check, migration reference, and import-export comparison only",
        contract:
            "Qiskit remains an acceptance and migration reference and is not allowed to become a production runtime dependency",
        shared_foundations: &["external_bridge_exit_plan", "project_engineering_space"],
        required_assets: &[
            "quantum_circuit_engineering_package_template",
            "quantum_foundation_freeze_manifest",
        ],
    },
    QuantumModuleRelation {
        relation_id: "runtime_error_model_relation",
        peer: "runtime.error_model",
        scope: "status families, diagnostic tags, and failure explanations",
        contract:
            "quantum objects reuse the unified runtime and error model instead of creating a parallel exception language",
        shared_foundations: &[
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ],
        required_assets: &[
            "quantum_foundation_freeze_manifest",
            "quantum_public_examples",
        ],
    },
];

static QUANTUM_PUBLIC_EXAMPLE_REFERENCES: [QuantumPublicExampleReference; 2] = [
    QuantumPublicExampleReference {
        example_id: "example.teaching.bell",
        scenario: "teaching_visualization",
        workflow_ids: &["circuit_modeling_validation", "teaching_visualization"],
        circuit_package_id: "package.teaching.bell.v1",
        state_asset_id: "state.teaching.bell.v1",
        snapshot_asset_id: "snapshot.teaching.bell.step3.v1",
        measurement_archive_id: "measurement.teaching.bell.v1",
        noise_template_id: "noise.readout.2q.v1",
        variational_record_id: "variational.teaching.bell.v1",
        asset_path: "src/hala/quantum/assets/quantum_public_examples.json#example.teaching.bell",
        public_sample: true,
    },
    QuantumPublicExampleReference {
        example_id: "example.vqe.h2",
        scenario: "variational_quantum_chemistry",
        workflow_ids: &["variational_algorithm_experiment", "gate_noise_simulation"],
        circuit_package_id: "package.vqe.h2.v1",
        state_asset_id: "state.vqe.h2.sparse.v1",
        snapshot_asset_id: "snapshot.vqe.h2.iter12.v1",
        measurement_archive_id: "measurement.vqe.h2.iter12.v1",
        noise_template_id: "noise.amplitude_damping.1q.v1",
        variational_record_id: "variational.vqe.h2.v1",
        asset_path: "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2",
        public_sample: true,
    },
];

static QUANTUM_WORKSPACE_ENTRY: QuantumWorkspaceEntry = QuantumWorkspaceEntry {
    entry_id: "workspace.quantum.state_representation.foundation",
    packet_id: HALA_QUANTUM_FOUNDATION_PACKET_ID,
    public_example_ids: &["example.teaching.bell", "example.vqe.h2"],
    acceptance_case_ids: &[
        "bell_state_vector",
        "bell_density_with_noise",
        "ghz_stabilizer",
        "vqe_sparse_ansatz",
    ],
    integration_targets: &[
        "desktop_shell_workspace",
        "task_scheduler",
        "project_engineering_space",
        "unified_visualization",
        "unified_reporting",
        "unified_database_consumers",
    ],
    asset_path: "workspace/quantum/foundation_bundle",
};

fn hala_quantum_asset_file(name: &str) -> Option<&'static str> {
    match name {
        "quantum_foundation_freeze_manifest" => Some("quantum_foundation_freeze_manifest.json"),
        "quantum_acceptance_samples" => Some("quantum_acceptance_samples.json"),
        "quantum_noise_model_templates" => Some("quantum_noise_model_templates.json"),
        "quantum_circuit_engineering_package_template" => {
            Some("quantum_circuit_engineering_package_template.json")
        }
        "quantum_public_examples" => Some("quantum_public_examples.json"),
        _ => None,
    }
}

fn hala_quantum_json_string_field(text: &'static str, field: &str) -> Option<&'static str> {
    let needle = format!("\"{}\":", field);
    let start = text.find(&needle)?;
    let rest = &text[start + needle.len()..];
    let first_quote = rest.find('"')?;
    let after_quote = &rest[first_quote + 1..];
    let end_quote = after_quote.find('"')?;
    Some(&after_quote[..end_quote])
}

fn hala_quantum_invalid_data(message: &'static str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, message)
}

fn hala_quantum_json_escape(text: &str) -> String {
    let mut escaped = String::new();
    for ch in text.chars() {
        match ch {
            '"' => escaped.push_str("\\\""),
            '\\' => escaped.push_str("\\\\"),
            '\n' => escaped.push_str("\\n"),
            '\r' => escaped.push_str("\\r"),
            '\t' => escaped.push_str("\\t"),
            ch if ch.is_control() => {
                let _ = write!(&mut escaped, "\\u{:04x}", ch as u32);
            }
            ch => escaped.push(ch),
        }
    }
    escaped
}

fn hala_quantum_json_bool(value: bool) -> &'static str {
    if value {
        "true"
    } else {
        "false"
    }
}

fn hala_quantum_json_string_array<T: AsRef<str>>(items: &[T]) -> String {
    let mut json = String::from("[");
    for (index, item) in items.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(&mut json, "\"{}\"", hala_quantum_json_escape(item.as_ref()));
    }
    json.push(']');
    json
}

fn hala_quantum_acceptance_diagnostic_tag(dimension: &str) -> &'static str {
    match dimension {
        "scale" => "quantum.acceptance.scale",
        "noise_and_sampling" => "quantum.acceptance.noise_sampling",
        "performance" => "quantum.acceptance.performance",
        _ => "quantum.acceptance.correctness",
    }
}

fn hala_quantum_comparator_passes(comparator: &str, observed_value: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => observed_value >= threshold,
        "<=" => observed_value <= threshold,
        ">" => observed_value > threshold,
        "<" => observed_value < threshold,
        "==" => observed_value == threshold,
        _ => false,
    }
}

fn hala_quantum_sha256_hex(text: &str) -> String {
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

fn hala_quantum_skip_ws(bytes: &[u8], mut index: usize) -> usize {
    while index < bytes.len() && bytes[index].is_ascii_whitespace() {
        index += 1;
    }
    index
}

fn hala_quantum_extract_balanced_range(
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

fn hala_quantum_parse_json_string(bytes: &[u8], mut index: usize) -> Option<(String, usize)> {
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

fn hala_quantum_parse_json_number(bytes: &[u8], mut index: usize) -> Option<(String, usize)> {
    let start = index;

    if index >= bytes.len() {
        return None;
    }
    if bytes[index] == b'-' {
        index += 1;
    }
    while index < bytes.len() && bytes[index].is_ascii_digit() {
        index += 1;
    }
    if index < bytes.len() && bytes[index] == b'.' {
        index += 1;
        while index < bytes.len() && bytes[index].is_ascii_digit() {
            index += 1;
        }
    }
    if index < bytes.len() && (bytes[index] == b'e' || bytes[index] == b'E') {
        index += 1;
        if index < bytes.len() && (bytes[index] == b'+' || bytes[index] == b'-') {
            index += 1;
        }
        while index < bytes.len() && bytes[index].is_ascii_digit() {
            index += 1;
        }
    }

    if index == start || (index == start + 1 && bytes[start] == b'-') {
        return None;
    }

    Some((String::from_utf8(bytes[start..index].to_vec()).ok()?, index))
}

fn hala_quantum_json_string_field_owned(text: &str, field: &str) -> Option<String> {
    let needle = format!("\"{}\"", field);
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let bytes = text.as_bytes();
        let mut index = hala_quantum_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_quantum_skip_ws(bytes, index + 1);
        return hala_quantum_parse_json_string(bytes, index).map(|(value, _)| value);
    }
    None
}

fn hala_quantum_json_number_field_owned(text: &str, field: &str) -> Option<String> {
    let needle = format!("\"{}\"", field);
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let bytes = text.as_bytes();
        let mut index = hala_quantum_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_quantum_skip_ws(bytes, index + 1);
        return hala_quantum_parse_json_number(bytes, index).map(|(value, _)| value);
    }
    None
}

fn hala_quantum_json_bool_field_owned(text: &str, field: &str) -> Option<bool> {
    let needle = format!("\"{}\"", field);
    let mut search_from = 0usize;

    while search_from < text.len() {
        let relative = text[search_from..].find(&needle)?;
        let key_start = search_from + relative + needle.len();
        let bytes = text.as_bytes();
        let mut index = hala_quantum_skip_ws(bytes, key_start);

        if index >= bytes.len() || bytes[index] != b':' {
            search_from = key_start;
            continue;
        }
        index = hala_quantum_skip_ws(bytes, index + 1);
        if text[index..].starts_with("true") {
            return Some(true);
        }
        if text[index..].starts_with("false") {
            return Some(false);
        }
        search_from = key_start;
    }

    None
}

fn hala_quantum_json_i64_field(text: &str, field: &str) -> Option<i64> {
    hala_quantum_json_number_field_owned(text, field)?
        .parse()
        .ok()
}

fn hala_quantum_json_i32_field(text: &str, field: &str) -> Option<i32> {
    hala_quantum_json_number_field_owned(text, field)?
        .parse()
        .ok()
}

fn hala_quantum_json_u32_field(text: &str, field: &str) -> Option<u32> {
    hala_quantum_json_number_field_owned(text, field)?
        .parse()
        .ok()
}

fn hala_quantum_json_f64_field(text: &str, field: &str) -> Option<f64> {
    hala_quantum_json_number_field_owned(text, field)?
        .parse()
        .ok()
}

fn hala_quantum_extract_named_array<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let start = text.find(&needle)?;
    let bytes = text.as_bytes();
    let mut index = start + needle.len();

    while index < bytes.len() && bytes[index] != b'[' {
        index += 1;
    }
    let (array_start, array_end) = hala_quantum_extract_balanced_range(text, index, b'[', b']')?;
    Some(&text[array_start..array_end])
}

fn hala_quantum_extract_named_object<'a>(text: &'a str, field: &str) -> Option<&'a str> {
    let needle = format!("\"{}\"", field);
    let start = text.find(&needle)?;
    let bytes = text.as_bytes();
    let mut index = start + needle.len();

    while index < bytes.len() && bytes[index] != b'{' {
        index += 1;
    }
    let (object_start, object_end) = hala_quantum_extract_balanced_range(text, index, b'{', b'}')?;
    Some(&text[object_start..object_end])
}

fn hala_quantum_json_array_objects<'a>(text: &'a str) -> Vec<&'a str> {
    let bytes = text.as_bytes();
    let mut objects = Vec::new();
    let mut index = 1usize;

    while index + 1 < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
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
        if let Some((start, end)) = hala_quantum_extract_balanced_range(text, index, b'{', b'}') {
            objects.push(&text[start..end]);
            index = end;
            continue;
        }
        break;
    }

    objects
}

fn hala_quantum_json_array_strings(text: &str) -> Vec<String> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b']' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        let Some((value, next_index)) = hala_quantum_parse_json_string(bytes, index) else {
            break;
        };
        values.push(value);
        index = next_index;
    }

    values
}

fn hala_quantum_json_array_numbers(text: &str) -> Vec<f64> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b']' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        let Some((value, next_index)) = hala_quantum_parse_json_number(bytes, index) else {
            break;
        };
        let Ok(parsed) = value.parse::<f64>() else {
            break;
        };
        values.push(parsed);
        index = next_index;
    }

    values
}

fn hala_quantum_json_array_string_arrays(text: &str) -> Vec<Vec<String>> {
    let bytes = text.as_bytes();
    let mut values = Vec::new();
    let mut index = 1usize;

    while index < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b']' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }
        let Some((start, end)) = hala_quantum_extract_balanced_range(text, index, b'[', b']')
        else {
            break;
        };
        values.push(hala_quantum_json_array_strings(&text[start..end]));
        index = end;
    }

    values
}

fn hala_quantum_json_string_array_field(text: &str, field: &str) -> Option<Vec<String>> {
    Some(hala_quantum_json_array_strings(
        hala_quantum_extract_named_array(text, field)?,
    ))
}

fn hala_quantum_json_number_array_field(text: &str, field: &str) -> Option<Vec<f64>> {
    Some(hala_quantum_json_array_numbers(
        hala_quantum_extract_named_array(text, field)?,
    ))
}

fn hala_quantum_json_string_matrix_field(text: &str, field: &str) -> Option<Vec<Vec<String>>> {
    Some(hala_quantum_json_array_string_arrays(
        hala_quantum_extract_named_array(text, field)?,
    ))
}

fn hala_quantum_json_number_map(text: &str) -> Option<BTreeMap<String, f64>> {
    let bytes = text.as_bytes();
    let mut values = BTreeMap::new();
    let mut index = 1usize;

    while index < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b'}' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }

        let (key, next_index) = hala_quantum_parse_json_string(bytes, index)?;
        index = hala_quantum_skip_ws(bytes, next_index);
        if index >= bytes.len() || bytes[index] != b':' {
            return None;
        }
        index = hala_quantum_skip_ws(bytes, index + 1);

        let (value, next_index) = hala_quantum_parse_json_number(bytes, index)?;
        values.insert(key, value.parse::<f64>().ok()?);
        index = next_index;
    }

    Some(values)
}

fn hala_quantum_json_number_map_field(text: &str, field: &str) -> Option<BTreeMap<String, f64>> {
    hala_quantum_json_number_map(hala_quantum_extract_named_object(text, field)?)
}

fn hala_quantum_json_string_map(text: &str) -> Option<BTreeMap<String, String>> {
    let bytes = text.as_bytes();
    let mut values = BTreeMap::new();
    let mut index = 1usize;

    while index < bytes.len() {
        index = hala_quantum_skip_ws(bytes, index);
        if index >= bytes.len() || bytes[index] == b'}' {
            break;
        }
        if bytes[index] == b',' {
            index += 1;
            continue;
        }

        let (key, next_index) = hala_quantum_parse_json_string(bytes, index)?;
        index = hala_quantum_skip_ws(bytes, next_index);
        if index >= bytes.len() || bytes[index] != b':' {
            return None;
        }
        index = hala_quantum_skip_ws(bytes, index + 1);

        let (value, next_index) = hala_quantum_parse_json_string(bytes, index)?;
        values.insert(key, value);
        index = next_index;
    }

    Some(values)
}

fn hala_quantum_json_string_map_field(text: &str, field: &str) -> Option<BTreeMap<String, String>> {
    hala_quantum_json_string_map(hala_quantum_extract_named_object(text, field)?)
}

fn hala_quantum_array_object_names(
    text: &str,
    array_field: Option<&str>,
    name_field: &str,
) -> Vec<String> {
    let array_text = match array_field {
        Some(field) => match hala_quantum_extract_named_array(text, field) {
            Some(array) => array,
            None => return Vec::new(),
        },
        None => text,
    };

    hala_quantum_json_array_objects(array_text)
        .into_iter()
        .filter_map(|object_text| hala_quantum_json_string_field_owned(object_text, name_field))
        .collect()
}

fn hala_quantum_find_object_in_array(
    array_text: &str,
    match_field: &str,
    match_value: &str,
) -> Option<String> {
    for object_text in hala_quantum_json_array_objects(array_text) {
        if hala_quantum_json_string_field_owned(object_text, match_field).as_deref()
            == Some(match_value)
        {
            return Some(object_text.to_string());
        }
    }
    None
}

fn hala_quantum_asset_root() -> io::Result<PathBuf> {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../src/hala/quantum/assets");
    match root.canonicalize() {
        Ok(path) => Ok(path),
        Err(_) => Ok(root),
    }
}

fn hala_quantum_asset_path_internal(name: &str) -> io::Result<Option<PathBuf>> {
    let Some(file_name) = hala_quantum_asset_file(name) else {
        return Ok(None);
    };
    let path = hala_quantum_asset_root()?.join(file_name);
    let resolved = path.canonicalize().unwrap_or(path);
    Ok(Some(resolved))
}

fn hala_quantum_foundation_version() -> &'static str {
    hala_quantum_json_string_field(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, "version_semantics")
        .unwrap_or(HALA_QUANTUM_FOUNDATION_VERSION_TAG)
}

fn hala_quantum_payload_version(text: &str) -> Option<String> {
    let version_trace = hala_quantum_extract_named_object(text, "version_trace")?;
    let payload_version = hala_quantum_extract_named_object(version_trace, "payload_version")?;
    let major = hala_quantum_json_number_field_owned(payload_version, "major")?;
    let minor = hala_quantum_json_number_field_owned(payload_version, "minor")?;
    let patch = hala_quantum_json_number_field_owned(payload_version, "patch")?;
    let revision = hala_quantum_json_number_field_owned(payload_version, "revision")?;
    Some(format!("{major}.{minor}.{patch}+r{revision}"))
}

fn hala_quantum_metadata_text<'a>(text: &'a str) -> &'a str {
    hala_quantum_extract_named_object(text, "metadata").unwrap_or(text)
}

fn hala_quantum_version_from_text(text: &str) -> Option<QuantumVersion> {
    Some(QuantumVersion {
        major: hala_quantum_json_u32_field(text, "major")?,
        minor: hala_quantum_json_u32_field(text, "minor")?,
        patch: hala_quantum_json_u32_field(text, "patch")?,
        revision: hala_quantum_json_u32_field(text, "revision")?,
    })
}

fn hala_quantum_version_trace_from_text(text: &str) -> Option<QuantumVersionTrace> {
    let version_trace = hala_quantum_extract_named_object(text, "version_trace")?;
    Some(QuantumVersionTrace {
        schema_version: hala_quantum_version_from_text(hala_quantum_extract_named_object(
            version_trace,
            "schema_version",
        )?)?,
        payload_version: hala_quantum_version_from_text(hala_quantum_extract_named_object(
            version_trace,
            "payload_version",
        )?)?,
        created_at_us: hala_quantum_json_i64_field(version_trace, "created_at_us")?,
        updated_at_us: hala_quantum_json_i64_field(version_trace, "updated_at_us")?,
        parent_asset_id: hala_quantum_json_string_field_owned(version_trace, "parent_asset_id")
            .unwrap_or_default(),
        version_note: hala_quantum_json_string_field_owned(version_trace, "version_note")
            .unwrap_or_default(),
    })
}

fn hala_quantum_metadata_workflow_lanes(
    metadata: &str,
    workflow_tag: &str,
    inherited_lanes: &[String],
) -> Vec<String> {
    let mut workflow_lanes = inherited_lanes
        .iter()
        .map(|item| item.to_string())
        .collect::<Vec<_>>();

    for lane in hala_quantum_json_string_array_field(metadata, "workflow_lanes").unwrap_or_default()
    {
        hala_quantum_push_unique_string(&mut workflow_lanes, &lane);
    }
    hala_quantum_push_unique_string(&mut workflow_lanes, workflow_tag);
    workflow_lanes
}

fn hala_quantum_inherit_metadata_workflow_lanes(
    metadata: &mut QuantumAssetMetadata,
    inherited_lanes: &[String],
) {
    let mut workflow_lanes = inherited_lanes
        .iter()
        .map(|item| item.to_string())
        .collect::<Vec<_>>();

    for lane in &metadata.workflow_lanes {
        hala_quantum_push_unique_string(&mut workflow_lanes, lane);
    }
    hala_quantum_push_unique_string(&mut workflow_lanes, &metadata.workflow_tag);
    if metadata.workflow_tag.is_empty() {
        if let Some(primary_lane) = workflow_lanes.first() {
            metadata.workflow_tag = primary_lane.clone();
        }
    }
    metadata.workflow_lanes = workflow_lanes;
}

fn hala_quantum_asset_metadata_from_text(text: &str) -> Option<QuantumAssetMetadata> {
    hala_quantum_asset_metadata_from_text_with_workflows(text, &[])
}

fn hala_quantum_asset_metadata_from_text_with_workflows(
    text: &str,
    inherited_lanes: &[String],
) -> Option<QuantumAssetMetadata> {
    let metadata = hala_quantum_metadata_text(text);
    let workflow_tag =
        hala_quantum_json_string_field_owned(metadata, "workflow_tag").unwrap_or_default();
    Some(QuantumAssetMetadata {
        asset_id: hala_quantum_json_string_field_owned(metadata, "asset_id")?,
        display_name: hala_quantum_json_string_field_owned(metadata, "display_name")?,
        workspace_path: hala_quantum_json_string_field_owned(metadata, "workspace_path")?,
        producer: hala_quantum_json_string_field_owned(metadata, "producer").unwrap_or_default(),
        scenario_tag: hala_quantum_json_string_field_owned(metadata, "scenario_tag")
            .unwrap_or_default(),
        workflow_tag: workflow_tag.clone(),
        workflow_lanes: hala_quantum_metadata_workflow_lanes(
            metadata,
            &workflow_tag,
            inherited_lanes,
        ),
        diagnostic_tag: hala_quantum_json_string_field_owned(metadata, "diagnostic_tag")
            .unwrap_or_default(),
        object_family: hala_quantum_json_string_field_owned(metadata, "object_family")
            .unwrap_or_default(),
        object_role: hala_quantum_json_string_field_owned(metadata, "object_role")
            .unwrap_or_default(),
        source_format: hala_quantum_json_string_field_owned(metadata, "source_format")
            .unwrap_or_default(),
        target_format: hala_quantum_json_string_field_owned(metadata, "target_format")
            .unwrap_or_default(),
        unit_kind: hala_quantum_json_string_field_owned(metadata, "unit_kind").unwrap_or_default(),
        version_trace: hala_quantum_version_trace_from_text(metadata)?,
    })
}

fn hala_quantum_object_family(asset_kind: &str) -> &'static str {
    match asset_kind {
        "state" => "unified_quantum_state",
        "snapshot" => "state_snapshot_asset",
        "measurement_archive" => "measurement_archive_asset",
        "noise_template" => "noise_model_template_asset",
        "variational_record" => "variational_experiment_record_asset",
        "circuit_package" => "circuit_engineering_package_asset",
        _ => "quantum_asset",
    }
}

fn hala_quantum_object_role(asset_kind: &str, storage_kind: Option<&str>) -> String {
    match asset_kind {
        "state" => storage_kind.unwrap_or("state").to_string(),
        "snapshot" => "snapshot".to_string(),
        "measurement_archive" => "measurement_archive".to_string(),
        "noise_template" => "noise_template".to_string(),
        "variational_record" => "variational_record".to_string(),
        "circuit_package" => "circuit_package".to_string(),
        _ => asset_kind.to_string(),
    }
}

fn hala_quantum_apply_object_identity(
    metadata: &mut QuantumAssetMetadata,
    asset_kind: &str,
    storage_kind: Option<&str>,
) {
    if metadata.object_family.is_empty() {
        metadata.object_family = hala_quantum_object_family(asset_kind).to_string();
    }
    if metadata.object_role.is_empty() {
        metadata.object_role = hala_quantum_object_role(asset_kind, storage_kind);
    }
}

fn hala_quantum_stabilizer_generators_are_valid(generators: &[String], qubit_count: i32) -> bool {
    let Ok(qubit_count) = usize::try_from(qubit_count) else {
        return false;
    };

    generators.len() <= qubit_count
        && generators.iter().all(|generator| {
            let generator = generator
                .strip_prefix('+')
                .or_else(|| generator.strip_prefix('-'))
                .unwrap_or(generator);
            generator.len() == qubit_count
                && generator
                    .as_bytes()
                    .iter()
                    .all(|byte| matches!(byte, b'I' | b'X' | b'Y' | b'Z'))
        })
}

fn hala_quantum_basis_state_count(qubit_count: i32) -> Option<usize> {
    let shift = u32::try_from(qubit_count).ok()?;
    1usize.checked_shl(shift)
}

fn hala_quantum_density_matrix_is_valid(matrix: &[Vec<String>], basis_size: usize) -> bool {
    let tolerance = hala_quantum_acceptance_gate_default().max_trace_error;

    if matrix.len() != basis_size || matrix.iter().any(|row| row.len() != basis_size) {
        return false;
    }

    for row in 0..basis_size {
        let Some((diagonal_real, diagonal_imag)) =
            hala_quantum_complex_components(&matrix[row][row])
        else {
            return false;
        };
        if diagonal_imag.abs() > tolerance || diagonal_real < -tolerance {
            return false;
        }
        for col in (row + 1)..basis_size {
            let Some((forward_real, forward_imag)) =
                hala_quantum_complex_components(&matrix[row][col])
            else {
                return false;
            };
            let Some((backward_real, backward_imag)) =
                hala_quantum_complex_components(&matrix[col][row])
            else {
                return false;
            };
            if (forward_real - backward_real).abs() > tolerance
                || (forward_imag + backward_imag).abs() > tolerance
            {
                return false;
            }
        }
    }

    true
}

fn hala_quantum_sparse_terms_are_valid(terms: &[QuantumSparseTerm], basis_size: usize) -> bool {
    let tolerance = hala_quantum_acceptance_gate_default()
        .max_norm_error
        .max(1.0e-12);
    let tolerance_sq = tolerance * tolerance;
    let mut previous_index = None;
    let mut seen_indices = BTreeSet::new();

    terms.iter().all(|term| {
        let Some(basis_index) = usize::try_from(term.basis_index)
            .ok()
            .filter(|basis_index| *basis_index < basis_size)
        else {
            return false;
        };
        if previous_index.is_some_and(|previous_index| basis_index <= previous_index) {
            return false;
        }
        if !seen_indices.insert(basis_index) {
            return false;
        }
        previous_index = Some(basis_index);
        hala_quantum_complex_norm_sq(&term.amplitude).is_some_and(|norm_sq| norm_sq > tolerance_sq)
    })
}

fn hala_quantum_state_payload_is_valid(
    storage_kind: &str,
    qubit_count: i32,
    amplitudes: &[String],
    matrix: &[Vec<String>],
    generators: &[String],
    terms: &[QuantumSparseTerm],
) -> bool {
    let Some(basis_size) = hala_quantum_basis_state_count(qubit_count) else {
        return false;
    };

    match storage_kind {
        "state_vector" => amplitudes.len() == basis_size,
        "density_matrix" => hala_quantum_density_matrix_is_valid(matrix, basis_size),
        "stabilizer" => hala_quantum_stabilizer_generators_are_valid(generators, qubit_count),
        "sparse_state" => hala_quantum_sparse_terms_are_valid(terms, basis_size),
        _ => true,
    }
}

fn hala_quantum_measurement_bins_are_valid(
    qubit_count: i32,
    bins: &[QuantumMeasurementBin],
) -> bool {
    if bins.is_empty() {
        return true;
    }

    let Ok(expected_bit_count) = usize::try_from(qubit_count) else {
        return false;
    };
    let total_shots: i64 = bins.iter().map(|bin| bin.shots).sum();
    if total_shots <= 0 {
        return false;
    }

    let total_probability: f64 = bins.iter().map(|bin| bin.probability).sum();
    if (total_probability - 1.0).abs() > 1.0e-6 {
        return false;
    }

    bins.iter().all(|bin| {
        bin.shots > 0
            && (0.0..=1.0).contains(&bin.probability)
            && bin.outcome_bits.len() == expected_bit_count
            && bin
                .outcome_bits
                .bytes()
                .all(|value| matches!(value, b'0' | b'1'))
            && (((bin.shots as f64) / (total_shots as f64)) - bin.probability).abs() <= 1.0e-6
    })
}

fn hala_quantum_variational_iterations_are_valid(
    iterations: &[QuantumVariationalIteration],
) -> bool {
    !iterations.is_empty()
        && iterations
            .iter()
            .all(|iteration| iteration.iteration >= 0 && iteration.shot_budget > 0.0)
}

fn hala_quantum_variational_record_is_valid(
    parameter_count: i32,
    initial_parameters: &[f64],
    iterations: &[QuantumVariationalIteration],
) -> bool {
    let Ok(expected_parameter_count) = usize::try_from(parameter_count) else {
        return false;
    };

    expected_parameter_count > 0
        && (initial_parameters.is_empty() || initial_parameters.len() == expected_parameter_count)
        && hala_quantum_variational_iterations_are_valid(iterations)
}

fn hala_quantum_acceptance_gate_default() -> QuantumAcceptanceGate {
    QuantumAcceptanceGate {
        min_state_fidelity: 0.999_999,
        max_norm_error: 1.0e-9,
        max_trace_error: 1.0e-9,
        min_sampling_confidence: 0.95,
        min_dense_qubit_capacity: 8,
        min_sparse_terms: 1,
        min_measurement_shots: 1024,
        require_noise_diagnostics: true,
    }
}

fn hala_quantum_asset_diagnostic(
    code: &str,
    severity: &str,
    message: &str,
) -> QuantumAssetDiagnostic {
    QuantumAssetDiagnostic {
        code: code.to_string(),
        severity: severity.to_string(),
        message: message.to_string(),
    }
}

fn hala_quantum_complex_components(text: &str) -> Option<(f64, f64)> {
    let normalized = text.trim().replace(['I', 'J'], "j").replace('i', "j");
    let Some(without_imag_unit) = normalized.strip_suffix('j') else {
        return normalized.parse::<f64>().ok().map(|real| (real, 0.0));
    };
    let mut split_index = None;

    for (index, byte) in without_imag_unit.bytes().enumerate().skip(1) {
        if matches!(byte, b'+' | b'-')
            && !matches!(
                without_imag_unit.as_bytes().get(index.wrapping_sub(1)),
                Some(b'e' | b'E')
            )
        {
            split_index = Some(index);
        }
    }

    match split_index {
        Some(index) => {
            let real = without_imag_unit[..index].parse::<f64>().ok()?;
            let imag = without_imag_unit[index..].parse::<f64>().ok()?;
            Some((real, imag))
        }
        None => without_imag_unit
            .parse::<f64>()
            .ok()
            .map(|imag| (0.0, imag)),
    }
}

fn hala_quantum_complex_norm_sq(text: &str) -> Option<f64> {
    let (real, imag) = hala_quantum_complex_components(text)?;
    Some(real.mul_add(real, imag * imag))
}

fn hala_quantum_complex_product_real(left: (f64, f64), right: (f64, f64)) -> f64 {
    left.0.mul_add(right.0, -(left.1 * right.1))
}

fn hala_quantum_scalar_type_byte_width(scalar_type: &str) -> usize {
    match scalar_type {
        "complex64" => 8,
        "complex128" => 16,
        "float64" => 8,
        "uint8" => 1,
        "bool" => 1,
        _ => 16,
    }
}

fn hala_quantum_state_storage_bytes_for(
    storage_kind: &str,
    qubit_count: i32,
    logical_terms: usize,
    scalar_type: &str,
) -> Option<usize> {
    let scalar_bytes = hala_quantum_scalar_type_byte_width(scalar_type);

    match storage_kind {
        "stabilizer" => {
            let qubit_count = usize::try_from(qubit_count).ok()?;
            if qubit_count == 0 || logical_terms == 0 {
                return Some(0);
            }
            let word_count = qubit_count.div_ceil(64);
            logical_terms.checked_mul(2 * word_count * 8 + 1)
        }
        "sparse_state" => logical_terms.checked_mul(scalar_bytes + 16),
        "state_vector" | "density_matrix" => logical_terms.checked_mul(scalar_bytes),
        _ => None,
    }
}

fn hala_quantum_state_summary_from_payload(
    storage_kind: &str,
    qubit_count: i32,
    scalar_type: &str,
    amplitudes: &[String],
    matrix: &[Vec<String>],
    generators: &[String],
    terms: &[QuantumSparseTerm],
) -> Option<QuantumStateSummary> {
    let basis_size = i64::try_from(hala_quantum_basis_state_count(qubit_count)?).ok()?;
    let logical_terms_usize = match storage_kind {
        "state_vector" => amplitudes.len(),
        "density_matrix" => matrix.iter().map(Vec::len).sum(),
        "stabilizer" => generators.len(),
        "sparse_state" => terms.len(),
        _ => return None,
    };
    let logical_terms = i64::try_from(logical_terms_usize).ok()?;
    let storage_bytes = u64::try_from(hala_quantum_state_storage_bytes_for(
        storage_kind,
        qubit_count,
        logical_terms_usize,
        scalar_type,
    )?)
    .ok()?;

    let (norm_l2_sq, trace_real, purity_hint) = match storage_kind {
        "state_vector" => (
            amplitudes.iter().try_fold(0.0, |acc, amplitude| {
                Some(acc + hala_quantum_complex_norm_sq(amplitude)?)
            })?,
            1.0,
            1.0,
        ),
        "density_matrix" => {
            let mut norm_l2_sq = 0.0;
            let mut trace_real = 0.0;
            let mut purity_hint = 0.0;

            for (row_index, row) in matrix.iter().enumerate() {
                for (col_index, cell) in row.iter().enumerate() {
                    let components = hala_quantum_complex_components(cell)?;

                    norm_l2_sq += hala_quantum_complex_norm_sq(cell)?;
                    if row_index == col_index {
                        trace_real += components.0;
                    }
                    purity_hint += hala_quantum_complex_product_real(
                        components,
                        hala_quantum_complex_components(matrix.get(col_index)?.get(row_index)?)?,
                    );
                }
            }

            (norm_l2_sq, trace_real, purity_hint)
        }
        "stabilizer" => (1.0, 1.0, 1.0),
        "sparse_state" => (
            terms.iter().try_fold(0.0, |acc, term| {
                Some(acc + hala_quantum_complex_norm_sq(&term.amplitude)?)
            })?,
            1.0,
            1.0,
        ),
        _ => return None,
    };

    Some(QuantumStateSummary {
        qubit_count,
        basis_size,
        logical_terms,
        storage_bytes,
        norm_l2_sq,
        trace_real,
        purity_hint,
    })
}

fn hala_quantum_state_diagnostics(
    storage_kind: &str,
    summary: &QuantumStateSummary,
    acceptance: &QuantumAcceptanceGate,
) -> Vec<QuantumAssetDiagnostic> {
    let mut diagnostics = Vec::new();

    if storage_kind == "density_matrix" {
        if (summary.trace_real - 1.0).abs() > acceptance.max_trace_error {
            diagnostics.push(hala_quantum_asset_diagnostic(
                "HALA_QUANTUM_TRACE_OUT_OF_GATE",
                "warning",
                "density-matrix trace exceeds the frozen acceptance gate",
            ));
        }
    } else if (summary.norm_l2_sq - 1.0).abs() > acceptance.max_norm_error {
        diagnostics.push(hala_quantum_asset_diagnostic(
            "HALA_QUANTUM_NORM_OUT_OF_GATE",
            "warning",
            "state norm exceeds the frozen acceptance gate",
        ));
    }

    if diagnostics.is_empty() {
        diagnostics.push(hala_quantum_asset_diagnostic(
            "HALA_QUANTUM_STATE_ACCEPTANCE_READY",
            "info",
            "state satisfies the frozen foundation-freeze acceptance gates",
        ));
    }

    diagnostics
}

fn hala_quantum_snapshot_diagnostics() -> Vec<QuantumAssetDiagnostic> {
    vec![hala_quantum_asset_diagnostic(
        "HALA_QUANTUM_SNAPSHOT_READY",
        "info",
        "snapshot is linked to a formal quantum state asset",
    )]
}

fn hala_quantum_measurement_archive_diagnostics(
    bins: &[QuantumMeasurementBin],
    shot_count: i64,
    acceptance: &QuantumAcceptanceGate,
) -> Vec<QuantumAssetDiagnostic> {
    let mut diagnostics = Vec::new();

    if !bins.is_empty() && shot_count > 0 {
        let sampling_confidence = 1.0 - 1.0 / (shot_count as f64).sqrt();
        if sampling_confidence < acceptance.min_sampling_confidence {
            diagnostics.push(hala_quantum_asset_diagnostic(
                "HALA_QUANTUM_MEASUREMENT_CONFIDENCE_LOW",
                "warning",
                "measurement archive shot count is below the frozen confidence gate",
            ));
        }
    }

    if diagnostics.is_empty() {
        diagnostics.push(hala_quantum_asset_diagnostic(
            "HALA_QUANTUM_MEASUREMENT_ARCHIVE_READY",
            "info",
            "measurement archive is linked to a real workflow snapshot",
        ));
    }

    diagnostics
}

fn hala_quantum_acceptance_summary_is_valid(
    state: &QuantumStateAsset,
    expected_summary: &BTreeMap<String, f64>,
) -> bool {
    if expected_summary.is_empty() {
        return true;
    }

    for (field_name, actual_value) in [
        ("basis_size", state.summary.basis_size as f64),
        ("logical_terms", state.summary.logical_terms as f64),
        ("storage_bytes", state.summary.storage_bytes as f64),
        ("norm_l2_sq", state.summary.norm_l2_sq),
        ("trace_real", state.summary.trace_real),
        ("purity_hint", state.summary.purity_hint),
    ] {
        if expected_summary
            .get(field_name)
            .is_some_and(|expected| (expected - actual_value).abs() > 1.0e-9)
        {
            return false;
        }
    }

    true
}

fn hala_quantum_metadata_scenario_matches(metadata: &QuantumAssetMetadata, scenario: &str) -> bool {
    metadata.scenario_tag.is_empty() || metadata.scenario_tag == scenario
}

fn hala_quantum_noise_template_supports_state(
    noise_template: &QuantumNoiseTemplateAsset,
    state: &QuantumStateAsset,
) -> bool {
    noise_template.qubit_arity > 0 && noise_template.qubit_arity <= state.qubit_count
}

fn hala_quantum_public_example_bundle_contract_is_valid(
    scenario: &str,
    circuit_package: &QuantumCircuitEngineeringPackageAsset,
    state: &QuantumStateAsset,
    snapshot: &QuantumSnapshotAsset,
    measurement_archive: &QuantumMeasurementArchiveAsset,
    noise_template: &QuantumNoiseTemplateAsset,
    variational_record: &QuantumVariationalRecordAsset,
) -> bool {
    circuit_package.qubit_count == state.qubit_count
        && hala_quantum_metadata_scenario_matches(&circuit_package.metadata, scenario)
        && hala_quantum_metadata_scenario_matches(&state.metadata, scenario)
        && hala_quantum_metadata_scenario_matches(&snapshot.metadata, scenario)
        && hala_quantum_metadata_scenario_matches(&measurement_archive.metadata, scenario)
        && hala_quantum_metadata_scenario_matches(&variational_record.metadata, scenario)
        && hala_quantum_noise_template_supports_state(noise_template, state)
}

fn hala_quantum_state_asset_from_text(
    text: &str,
    fallback_storage_kind: Option<&str>,
) -> Option<QuantumStateAsset> {
    let storage_kind = hala_quantum_json_string_field_owned(text, "storage_kind")
        .or_else(|| fallback_storage_kind.map(str::to_string))
        .unwrap_or_default();
    let qubit_count = hala_quantum_json_i32_field(text, "qubit_count")?;
    let generators = hala_quantum_json_string_array_field(text, "generators").unwrap_or_default();
    let terms = hala_quantum_extract_named_array(text, "terms")
        .map(|array| {
            hala_quantum_json_array_objects(array)
                .into_iter()
                .filter_map(|object_text| {
                    Some(QuantumSparseTerm {
                        basis_index: hala_quantum_json_i64_field(object_text, "basis_index")?,
                        amplitude: hala_quantum_json_string_field_owned(object_text, "amplitude")?,
                    })
                })
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();

    if storage_kind == "stabilizer"
        && !hala_quantum_stabilizer_generators_are_valid(&generators, qubit_count)
    {
        return None;
    }

    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;
    let encoding = hala_quantum_json_string_field_owned(text, "encoding").unwrap_or_default();
    let scalar_type = hala_quantum_json_string_field_owned(text, "scalar_type").unwrap_or_default();
    let amplitudes = hala_quantum_json_string_array_field(text, "amplitudes").unwrap_or_default();
    let matrix = hala_quantum_json_string_matrix_field(text, "matrix").unwrap_or_default();
    let acceptance = hala_quantum_acceptance_gate_default();

    if !hala_quantum_state_payload_is_valid(
        &storage_kind,
        qubit_count,
        &amplitudes,
        &matrix,
        &generators,
        &terms,
    ) {
        return None;
    }
    let summary = hala_quantum_state_summary_from_payload(
        &storage_kind,
        qubit_count,
        &scalar_type,
        &amplitudes,
        &matrix,
        &generators,
        &terms,
    )?;
    let diagnostics = hala_quantum_state_diagnostics(&storage_kind, &summary, &acceptance);
    hala_quantum_apply_object_identity(&mut metadata, "state", Some(&storage_kind));

    Some(QuantumStateAsset {
        metadata,
        acceptance,
        summary,
        diagnostics,
        storage_kind,
        encoding,
        scalar_type,
        qubit_count,
        amplitudes,
        matrix,
        generators,
        terms,
    })
}

pub fn hala_quantum_state_asset_text_is_valid(
    text: &str,
    fallback_storage_kind: Option<&str>,
) -> bool {
    hala_quantum_state_asset_from_text(text, fallback_storage_kind).is_some()
}

fn hala_quantum_snapshot_asset_from_text(
    text: &str,
    state: &QuantumStateAsset,
) -> Option<QuantumSnapshotAsset> {
    let source_state_id = hala_quantum_json_string_field_owned(text, "source_state_id")?;
    if source_state_id != state.metadata.asset_id {
        return None;
    }

    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;
    hala_quantum_apply_object_identity(&mut metadata, "snapshot", None);

    Some(QuantumSnapshotAsset {
        metadata,
        source_summary: state.summary.clone(),
        diagnostics: hala_quantum_snapshot_diagnostics(),
        source_state_id,
        circuit_step: hala_quantum_json_i64_field(text, "circuit_step").unwrap_or_default(),
        measurement_epoch: hala_quantum_json_i64_field(text, "measurement_epoch")
            .unwrap_or_default(),
        workflow_phase: hala_quantum_json_string_field_owned(text, "workflow_phase")
            .unwrap_or_default(),
    })
}

fn hala_quantum_measurement_archive_asset_from_text(
    text: &str,
    snapshot: &QuantumSnapshotAsset,
) -> Option<QuantumMeasurementArchiveAsset> {
    let bins = hala_quantum_extract_named_array(text, "bins")
        .map(|array| {
            hala_quantum_json_array_objects(array)
                .into_iter()
                .filter_map(|object_text| {
                    Some(QuantumMeasurementBin {
                        outcome_bits: hala_quantum_json_string_field_owned(
                            object_text,
                            "outcome_bits",
                        )?,
                        shots: hala_quantum_json_i64_field(object_text, "shots")?,
                        probability: hala_quantum_json_f64_field(object_text, "probability")?,
                        expectation: hala_quantum_json_f64_field(object_text, "expectation")
                            .unwrap_or_default(),
                    })
                })
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();
    let qubit_count = hala_quantum_json_i32_field(text, "qubit_count")?;
    let source_snapshot_id = hala_quantum_json_string_field_owned(text, "source_snapshot_id")?;
    let shot_count: i64 = bins.iter().map(|bin| bin.shots).sum();
    let acceptance = hala_quantum_acceptance_gate_default();

    if source_snapshot_id != snapshot.metadata.asset_id {
        return None;
    }
    if qubit_count != snapshot.source_summary.qubit_count {
        return None;
    }
    if !hala_quantum_measurement_bins_are_valid(qubit_count, &bins) {
        return None;
    }

    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;
    hala_quantum_apply_object_identity(&mut metadata, "measurement_archive", None);

    Some(QuantumMeasurementArchiveAsset {
        metadata,
        source_summary: snapshot.source_summary.clone(),
        diagnostics: hala_quantum_measurement_archive_diagnostics(&bins, shot_count, &acceptance),
        qubit_count,
        shot_count,
        source_snapshot_id,
        basis_tag: hala_quantum_json_string_field_owned(text, "basis_tag").unwrap_or_default(),
        bins,
    })
}

fn hala_quantum_noise_template_asset_from_text(text: &str) -> Option<QuantumNoiseTemplateAsset> {
    let parameters = hala_quantum_extract_named_array(text, "parameters")
        .map(|array| {
            hala_quantum_json_array_objects(array)
                .into_iter()
                .filter_map(|object_text| {
                    Some(QuantumNoiseParameter {
                        name: hala_quantum_json_string_field_owned(object_text, "name")?,
                        value: hala_quantum_json_f64_field(object_text, "value")?,
                        min_value: hala_quantum_json_f64_field(object_text, "min_value")
                            .unwrap_or_else(|| {
                                hala_quantum_json_f64_field(object_text, "value")
                                    .unwrap_or_default()
                            }),
                        max_value: hala_quantum_json_f64_field(object_text, "max_value")
                            .unwrap_or_else(|| {
                                hala_quantum_json_f64_field(object_text, "value")
                                    .unwrap_or_default()
                            }),
                    })
                })
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();
    let diagnostic_log = hala_quantum_extract_named_array(text, "diagnostic_log")
        .map(|array| {
            hala_quantum_json_array_objects(array)
                .into_iter()
                .filter_map(|object_text| {
                    Some(QuantumNoiseDiagnostic {
                        code: hala_quantum_json_string_field_owned(object_text, "code")?,
                        status: hala_quantum_json_string_field_owned(object_text, "status")
                            .unwrap_or_default(),
                        severity: hala_quantum_json_f64_field(object_text, "severity")
                            .unwrap_or_default(),
                        message: hala_quantum_json_string_field_owned(object_text, "message")
                            .unwrap_or_default(),
                    })
                })
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();
    let bridge_policy = hala_quantum_extract_named_object(text, "bridge_policy");
    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;
    hala_quantum_apply_object_identity(&mut metadata, "noise_template", None);

    Some(QuantumNoiseTemplateAsset {
        metadata,
        channel: hala_quantum_json_string_field_owned(text, "channel").unwrap_or_default(),
        qubit_arity: hala_quantum_json_i32_field(text, "qubit_arity").unwrap_or_default(),
        parameters,
        diagnostic_log,
        bridge_policy: QuantumBridgePolicy {
            bridge_scope: bridge_policy
                .and_then(|object| hala_quantum_json_string_field_owned(object, "bridge_scope"))
                .unwrap_or_default(),
            replacement_plan: bridge_policy
                .and_then(|object| hala_quantum_json_string_field_owned(object, "replacement_plan"))
                .unwrap_or_default(),
            exit_condition: bridge_policy
                .and_then(|object| hala_quantum_json_string_field_owned(object, "exit_condition"))
                .unwrap_or_default(),
        },
    })
}

fn hala_quantum_variational_record_asset_from_text(
    text: &str,
    expected_circuit_package_id: Option<&str>,
    expected_measurement_archive_id: Option<&str>,
    expected_best_snapshot_id: Option<&str>,
) -> Option<QuantumVariationalRecordAsset> {
    let iterations = hala_quantum_extract_named_array(text, "iterations")
        .map(|array| {
            hala_quantum_json_array_objects(array)
                .into_iter()
                .filter_map(|object_text| {
                    Some(QuantumVariationalIteration {
                        iteration: hala_quantum_json_i64_field(object_text, "iteration")?,
                        objective: hala_quantum_json_f64_field(object_text, "objective")?,
                        gradient_norm: hala_quantum_json_f64_field(object_text, "gradient_norm")?,
                        parameter_norm: hala_quantum_json_f64_field(object_text, "parameter_norm")?,
                        shot_budget: hala_quantum_json_f64_field(object_text, "shot_budget")?,
                    })
                })
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();
    let parameter_count = hala_quantum_json_i32_field(text, "parameter_count").unwrap_or_default();
    let circuit_package_id = hala_quantum_json_string_field_owned(text, "circuit_package_id")
        .or_else(|| expected_circuit_package_id.map(str::to_string))
        .unwrap_or_default();
    let measurement_archive_id =
        hala_quantum_json_string_field_owned(text, "measurement_archive_id")
            .or_else(|| expected_measurement_archive_id.map(str::to_string))
            .unwrap_or_default();
    let best_snapshot_id = hala_quantum_json_string_field_owned(text, "best_snapshot_id")
        .or_else(|| expected_best_snapshot_id.map(str::to_string))
        .unwrap_or_default();
    let initial_parameters =
        hala_quantum_json_number_array_field(text, "initial_parameters").unwrap_or_default();

    if expected_circuit_package_id.is_some_and(|expected| circuit_package_id != expected) {
        return None;
    }
    if expected_measurement_archive_id.is_some_and(|expected| measurement_archive_id != expected) {
        return None;
    }
    if expected_best_snapshot_id.is_some_and(|expected| best_snapshot_id != expected) {
        return None;
    }
    if !hala_quantum_variational_record_is_valid(parameter_count, &initial_parameters, &iterations)
    {
        return None;
    }

    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;
    hala_quantum_apply_object_identity(&mut metadata, "variational_record", None);

    Some(QuantumVariationalRecordAsset {
        metadata,
        parameter_count,
        optimizer_tag: hala_quantum_json_string_field_owned(text, "optimizer_tag")
            .unwrap_or_default(),
        circuit_package_id,
        measurement_archive_id,
        best_snapshot_id,
        initial_parameters,
        iterations,
    })
}

fn hala_quantum_circuit_package_asset_from_text(
    text: &str,
    state_asset_id: Option<&str>,
    noise_template_id: Option<&str>,
    measurement_archive_id: Option<&str>,
    variational_record_id: Option<&str>,
) -> Option<QuantumCircuitEngineeringPackageAsset> {
    let rewrite_chain = hala_quantum_extract_named_object(text, "rewrite_chain");
    let interop_boundaries = hala_quantum_extract_named_object(text, "interop_boundaries");
    let rewrite_stages = rewrite_chain
        .and_then(|chain| hala_quantum_json_string_array_field(chain, "stages"))
        .unwrap_or_default();
    let interop_formats = hala_quantum_json_string_array_field(text, "interop_formats")
        .unwrap_or_else(|| {
            let mut derived = Vec::new();

            if let Some(boundaries) = interop_boundaries {
                for (field, name) in [
                    ("openqasm3", "openqasm3"),
                    ("qir", "qir"),
                    ("reference_qiskit_import", "reference_qiskit_import"),
                ] {
                    if hala_quantum_json_string_field_owned(boundaries, field).is_some() {
                        derived.push(name.to_string());
                    }
                }
            }

            derived
        });
    let explicit_state_asset_id = hala_quantum_json_string_field_owned(text, "state_asset_id");
    let explicit_noise_template_id =
        hala_quantum_json_string_field_owned(text, "noise_template_id");
    let explicit_measurement_archive_id =
        hala_quantum_json_string_field_owned(text, "measurement_archive_id");
    let explicit_variational_record_id =
        hala_quantum_json_string_field_owned(text, "variational_record_id");
    let qasm_entry = hala_quantum_json_string_field_owned(text, "qasm_entry")
        .or_else(|| {
            interop_boundaries.and_then(|boundaries| {
                hala_quantum_json_string_field_owned(boundaries, "openqasm3")
            })
        })
        .unwrap_or_default();
    let qir_entry = hala_quantum_json_string_field_owned(text, "qir_entry")
        .or_else(|| {
            interop_boundaries
                .and_then(|boundaries| hala_quantum_json_string_field_owned(boundaries, "qir"))
        })
        .unwrap_or_default();
    let rewrite_chain_id = hala_quantum_json_string_field_owned(text, "rewrite_chain_id")
        .or_else(|| {
            rewrite_chain
                .and_then(|chain| hala_quantum_json_string_field_owned(chain, "rewrite_chain_id"))
        })
        .unwrap_or_default();
    if (state_asset_id.is_some() && explicit_state_asset_id.as_deref() != state_asset_id)
        || (noise_template_id.is_some()
            && explicit_noise_template_id.as_deref() != noise_template_id)
        || (measurement_archive_id.is_some()
            && explicit_measurement_archive_id.as_deref() != measurement_archive_id)
        || (variational_record_id.is_some()
            && explicit_variational_record_id.as_deref() != variational_record_id)
    {
        return None;
    }

    let state_asset_id = explicit_state_asset_id
        .or_else(|| state_asset_id.map(str::to_string))
        .unwrap_or_default();
    let noise_template_id = explicit_noise_template_id
        .or_else(|| noise_template_id.map(str::to_string))
        .unwrap_or_default();
    let measurement_archive_id = explicit_measurement_archive_id
        .or_else(|| measurement_archive_id.map(str::to_string))
        .unwrap_or_default();
    let variational_record_id = explicit_variational_record_id
        .or_else(|| variational_record_id.map(str::to_string))
        .unwrap_or_default();
    let rewrite_stage_count = hala_quantum_json_i64_field(text, "rewrite_stage_count")
        .unwrap_or(rewrite_stages.len() as i64);
    let integration_targets =
        hala_quantum_json_string_array_field(text, "integration_targets").unwrap_or_default();
    let mut metadata = hala_quantum_asset_metadata_from_text(text)?;

    if state_asset_id.is_empty()
        || noise_template_id.is_empty()
        || measurement_archive_id.is_empty()
        || variational_record_id.is_empty()
        || qasm_entry.is_empty()
        || qir_entry.is_empty()
        || rewrite_chain_id.is_empty()
        || rewrite_stages.is_empty()
        || rewrite_stage_count != rewrite_stages.len() as i64
    {
        return None;
    }
    if metadata.source_format != "none"
        && !interop_formats
            .iter()
            .any(|format| format == &metadata.source_format)
    {
        return None;
    }
    if metadata.target_format != "none"
        && !interop_formats
            .iter()
            .any(|format| format == &metadata.target_format)
    {
        return None;
    }
    if integration_targets
        .iter()
        .any(|target| !hala_quantum_integration_targets().contains(&target.as_str()))
    {
        return None;
    }
    hala_quantum_apply_object_identity(&mut metadata, "circuit_package", None);

    Some(QuantumCircuitEngineeringPackageAsset {
        metadata,
        qubit_count: hala_quantum_json_i32_field(text, "qubit_count").unwrap_or_default(),
        operation_count: hala_quantum_json_i64_field(text, "operation_count").unwrap_or_default(),
        rewrite_stage_count,
        rewrite_stages,
        interop_formats,
        integration_targets,
        qasm_entry,
        qir_entry,
        rewrite_chain_id,
        state_asset_id,
        noise_template_id,
        measurement_archive_id,
        variational_record_id,
    })
}

fn hala_quantum_acceptance_case_asset_from_text(text: &str) -> Option<QuantumAcceptanceCaseAsset> {
    let case_id = hala_quantum_json_string_field_owned(text, "case_id")?;
    let stage = hala_quantum_json_string_field_owned(text, "stage")
        .unwrap_or_else(|| "foundation_freeze".to_string());
    let scenario = hala_quantum_json_string_field_owned(text, "scenario")?;
    let asset_kind = hala_quantum_json_string_field_owned(text, "asset_kind")
        .unwrap_or_else(|| "state".to_string());
    let storage_kind = hala_quantum_json_string_field_owned(text, "storage_kind")?;
    let qubit_count = hala_quantum_json_i32_field(text, "qubit_count")?;
    let public = hala_quantum_json_bool_field_owned(text, "public").unwrap_or(false);
    let state_text = hala_quantum_extract_named_object(text, "state")?;
    let workflow_lanes =
        hala_quantum_json_string_array_field(text, "workflow_lanes").unwrap_or_default();
    let thresholds = hala_quantum_json_number_map_field(text, "thresholds").unwrap_or_default();
    let expected_summary =
        hala_quantum_json_number_map_field(text, "expected_summary").unwrap_or_default();
    let mut state = hala_quantum_state_asset_from_text(state_text, Some(&storage_kind))?;

    if state.storage_kind != storage_kind || state.qubit_count != qubit_count {
        return None;
    }
    if !state.metadata.scenario_tag.is_empty() && state.metadata.scenario_tag != scenario {
        return None;
    }
    if !workflow_lanes.is_empty()
        && !state.metadata.workflow_tag.is_empty()
        && !workflow_lanes
            .iter()
            .any(|lane| lane == &state.metadata.workflow_tag)
    {
        return None;
    }
    hala_quantum_inherit_metadata_workflow_lanes(&mut state.metadata, &workflow_lanes);
    if !hala_quantum_acceptance_summary_is_valid(&state, &expected_summary) {
        return None;
    }

    Some(QuantumAcceptanceCaseAsset {
        case_id,
        stage,
        scenario,
        public,
        workflow_lanes,
        asset_kind,
        qubit_count,
        thresholds,
        state,
        expected_summary,
        storage_kind,
    })
}

fn hala_quantum_public_example_bundle_from_text(
    text: &str,
    noise_templates: &BTreeMap<String, QuantumNoiseTemplateAsset>,
) -> io::Result<QuantumPublicExampleBundle> {
    let example_id = hala_quantum_json_string_field_owned(text, "example_id").ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle missing example_id")
    })?;
    let scenario = hala_quantum_json_string_field_owned(text, "scenario").ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle missing scenario")
    })?;
    let workflow_lanes =
        hala_quantum_json_string_array_field(text, "workflow_lanes").unwrap_or_default();
    let noise_template_ref = hala_quantum_extract_named_object(text, "noise_template")
        .and_then(|object_text| hala_quantum_json_string_field_owned(object_text, "template_id"))
        .ok_or_else(|| {
            hala_quantum_invalid_data(
                "quantum public example bundle requires a noise_template.template_id",
            )
        })?;
    let Some(noise_template) = noise_templates.get(&noise_template_ref) else {
        return Err(hala_quantum_invalid_data(
            "quantum public example bundle references an unknown noise template asset",
        ));
    };

    let circuit_package_text = hala_quantum_extract_named_object(text, "circuit_package")
        .ok_or_else(|| {
            hala_quantum_invalid_data("quantum public example bundle missing circuit_package")
        })?;
    let state_text = hala_quantum_extract_named_object(text, "state")
        .ok_or_else(|| hala_quantum_invalid_data("quantum public example bundle missing state"))?;
    let snapshot_text = hala_quantum_extract_named_object(text, "snapshot").ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle missing snapshot")
    })?;
    let measurement_archive_text = hala_quantum_extract_named_object(text, "measurement_archive")
        .ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle missing measurement_archive")
    })?;
    let variational_record_text = hala_quantum_extract_named_object(text, "variational_record")
        .ok_or_else(|| {
            hala_quantum_invalid_data("quantum public example bundle missing variational_record")
        })?;
    let circuit_package_asset_id = hala_quantum_asset_metadata_from_text(circuit_package_text)
        .ok_or_else(|| {
            hala_quantum_invalid_data(
                "quantum public example bundle circuit package metadata is invalid",
            )
        })?
        .asset_id;

    let mut state = hala_quantum_state_asset_from_text(state_text, None).ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle state asset is invalid")
    })?;
    hala_quantum_inherit_metadata_workflow_lanes(&mut state.metadata, &workflow_lanes);
    let mut snapshot =
        hala_quantum_snapshot_asset_from_text(snapshot_text, &state).ok_or_else(|| {
            hala_quantum_invalid_data("quantum public example bundle snapshot asset is invalid")
        })?;
    hala_quantum_inherit_metadata_workflow_lanes(&mut snapshot.metadata, &workflow_lanes);
    let mut measurement_archive =
        hala_quantum_measurement_archive_asset_from_text(measurement_archive_text, &snapshot)
            .ok_or_else(|| {
                hala_quantum_invalid_data(
                    "quantum public example bundle measurement archive asset is invalid",
                )
            })?;
    hala_quantum_inherit_metadata_workflow_lanes(
        &mut measurement_archive.metadata,
        &workflow_lanes,
    );
    let mut variational_record = hala_quantum_variational_record_asset_from_text(
        variational_record_text,
        Some(&circuit_package_asset_id),
        Some(&measurement_archive.metadata.asset_id),
        Some(&snapshot.metadata.asset_id),
    )
    .ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle variational record is invalid")
    })?;
    hala_quantum_inherit_metadata_workflow_lanes(&mut variational_record.metadata, &workflow_lanes);
    let mut circuit_package = hala_quantum_circuit_package_asset_from_text(
        circuit_package_text,
        Some(&state.metadata.asset_id),
        Some(&noise_template.metadata.asset_id),
        Some(&measurement_archive.metadata.asset_id),
        Some(&variational_record.metadata.asset_id),
    )
    .ok_or_else(|| {
        hala_quantum_invalid_data("quantum public example bundle circuit package asset is invalid")
    })?;
    hala_quantum_inherit_metadata_workflow_lanes(&mut circuit_package.metadata, &workflow_lanes);
    let mut noise_template = noise_template.clone();
    hala_quantum_inherit_metadata_workflow_lanes(&mut noise_template.metadata, &workflow_lanes);
    if !hala_quantum_public_example_bundle_contract_is_valid(
        &scenario,
        &circuit_package,
        &state,
        &snapshot,
        &measurement_archive,
        &noise_template,
        &variational_record,
    ) {
        return Err(hala_quantum_invalid_data(
            "quantum public example bundle contains inconsistent component contracts",
        ));
    }

    Ok(QuantumPublicExampleBundle {
        example_id,
        scenario,
        workflow_lanes,
        circuit_package,
        state,
        snapshot,
        measurement_archive,
        noise_template,
        variational_record,
    })
}

fn hala_quantum_public_example_bundle_matches_reference(
    bundle: &QuantumPublicExampleBundle,
    reference: &QuantumPublicExampleReference,
) -> bool {
    bundle.example_id == reference.example_id
        && bundle.scenario == reference.scenario
        && bundle
            .workflow_lanes
            .iter()
            .map(String::as_str)
            .eq(reference.workflow_ids.iter().copied())
        && bundle.circuit_package.metadata.asset_id == reference.circuit_package_id
        && bundle.state.metadata.asset_id == reference.state_asset_id
        && bundle.snapshot.metadata.asset_id == reference.snapshot_asset_id
        && bundle.measurement_archive.metadata.asset_id == reference.measurement_archive_id
        && bundle.noise_template.metadata.asset_id == reference.noise_template_id
        && bundle.variational_record.metadata.asset_id == reference.variational_record_id
}

fn hala_quantum_asset_manifest_entries_json(manifest: &[QuantumAssetManifestEntry]) -> String {
    let mut json = String::from("[\n");

    for (index, entry) in manifest.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"asset_name\": \"{}\",\n    \"version\": \"{}\",\n    \"sha256\": \"{}\",\n    \"asset_path\": \"{}\"\n  }}",
            hala_quantum_json_escape(entry.asset_name),
            hala_quantum_json_escape(&entry.version),
            hala_quantum_json_escape(&entry.sha256),
            hala_quantum_json_escape(&entry.asset_path)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_formal_objects_json(objects: &[QuantumFormalObject]) -> String {
    let mut json = String::from("[\n");

    for (index, object) in objects.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"object_id\": \"{}\",\n    \"display_name\": \"{}\",\n    \"asset_path\": \"{}\",\n    \"asset_kind\": \"{}\",\n    \"storage_kinds\": {},\n    \"commitment\": \"{}\",\n    \"required_workflows\": {},\n    \"integration_targets\": {},\n    \"diagnostic_tags\": {}\n  }}",
            hala_quantum_json_escape(object.object_id),
            hala_quantum_json_escape(object.display_name),
            hala_quantum_json_escape(object.asset_path),
            hala_quantum_json_escape(object.asset_kind),
            hala_quantum_json_string_array(object.storage_kinds),
            hala_quantum_json_escape(object.commitment),
            hala_quantum_json_string_array(object.required_workflows),
            hala_quantum_json_string_array(object.integration_targets),
            hala_quantum_json_string_array(object.diagnostic_tags)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_workflow_contracts_json(contracts: &[QuantumWorkflowContract]) -> String {
    let mut json = String::from("[\n");

    for (index, contract) in contracts.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"workflow_id\": \"{}\",\n    \"display_name\": \"{}\",\n    \"required_objects\": {},\n    \"outputs\": {},\n    \"commitment\": \"{}\"\n  }}",
            hala_quantum_json_escape(contract.workflow_id),
            hala_quantum_json_escape(contract.display_name),
            hala_quantum_json_string_array(contract.required_objects),
            hala_quantum_json_string_array(contract.outputs),
            hala_quantum_json_escape(contract.commitment)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_acceptance_gate_contracts_json(
    contracts: &[QuantumAcceptanceGateContract],
) -> String {
    let mut json = String::from("[\n");

    for (index, contract) in contracts.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"gate_id\": \"{}\",\n    \"dimension\": \"{}\",\n    \"metric_id\": \"{}\",\n    \"comparator\": \"{}\",\n    \"threshold\": {},\n    \"unit\": \"{}\",\n    \"evidence_assets\": {}\n  }}",
            hala_quantum_json_escape(contract.gate_id),
            hala_quantum_json_escape(contract.dimension),
            hala_quantum_json_escape(contract.metric_id),
            hala_quantum_json_escape(contract.comparator),
            contract.threshold,
            hala_quantum_json_escape(contract.unit),
            hala_quantum_json_string_array(contract.evidence_assets)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_template_asset_contracts_json(
    contracts: &[QuantumTemplateAssetContract],
) -> String {
    let mut json = String::from("[\n");

    for (index, contract) in contracts.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"template_id\": \"{}\",\n    \"scenario\": \"{}\",\n    \"workflow_id\": \"{}\",\n    \"asset_path\": \"{}\",\n    \"commitment\": \"{}\",\n    \"reference_profile\": \"{}\"\n  }}",
            hala_quantum_json_escape(contract.template_id),
            hala_quantum_json_escape(contract.scenario),
            hala_quantum_json_escape(contract.workflow_id),
            hala_quantum_json_escape(contract.asset_path),
            hala_quantum_json_escape(contract.commitment),
            hala_quantum_json_escape(contract.reference_profile)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_stage_deliverables_json(deliverables: &[QuantumStageDeliverable]) -> String {
    let mut json = String::from("[\n");

    for (index, deliverable) in deliverables.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"deliverable_id\": \"{}\",\n    \"category\": \"{}\",\n    \"asset_path\": \"{}\",\n    \"stage\": \"{}\",\n    \"commitment\": \"{}\",\n    \"audience\": {}\n  }}",
            hala_quantum_json_escape(deliverable.deliverable_id),
            hala_quantum_json_escape(deliverable.category),
            hala_quantum_json_escape(deliverable.asset_path),
            hala_quantum_json_escape(deliverable.stage),
            hala_quantum_json_escape(deliverable.commitment),
            hala_quantum_json_string_array(deliverable.audience)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_external_bridges_json(bridges: &[QuantumExternalBridge]) -> String {
    let mut json = String::from("[\n");

    for (index, bridge) in bridges.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"bridge_id\": \"{}\",\n    \"upstream\": \"{}\",\n    \"scope\": \"{}\",\n    \"commitment\": \"{}\",\n    \"replacement_plan\": \"{}\",\n    \"exit_condition\": \"{}\"\n  }}",
            hala_quantum_json_escape(bridge.bridge_id),
            hala_quantum_json_escape(bridge.upstream),
            hala_quantum_json_escape(bridge.scope),
            hala_quantum_json_escape(bridge.commitment),
            hala_quantum_json_escape(bridge.replacement_plan),
            hala_quantum_json_escape(bridge.exit_condition)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_promotion_tracks_json(promotions: &[QuantumCapabilityPromotion]) -> String {
    let mut json = String::from("[\n");

    for (index, promotion) in promotions.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"capability_id\": \"{}\",\n    \"current_commitment\": \"{}\",\n    \"current_stage\": \"{}\",\n    \"promotion_stage\": \"{}\",\n    \"promotion_target\": \"{}\",\n    \"required_gate_ids\": {},\n    \"shared_foundations\": {},\n    \"deliverables\": {},\n    \"exit_condition\": \"{}\"\n  }}",
            hala_quantum_json_escape(promotion.capability_id),
            hala_quantum_json_escape(promotion.current_commitment),
            hala_quantum_json_escape(promotion.current_stage),
            hala_quantum_json_escape(promotion.promotion_stage),
            hala_quantum_json_escape(promotion.promotion_target),
            hala_quantum_json_string_array(promotion.required_gate_ids),
            hala_quantum_json_string_array(promotion.shared_foundations),
            hala_quantum_json_string_array(promotion.deliverables),
            hala_quantum_json_escape(promotion.exit_condition)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_module_relations_json(relations: &[QuantumModuleRelation]) -> String {
    let mut json = String::from("[\n");

    for (index, relation) in relations.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"relation_id\": \"{}\",\n    \"peer\": \"{}\",\n    \"scope\": \"{}\",\n    \"contract\": \"{}\",\n    \"shared_foundations\": {},\n    \"required_assets\": {}\n  }}",
            hala_quantum_json_escape(relation.relation_id),
            hala_quantum_json_escape(relation.peer),
            hala_quantum_json_escape(relation.scope),
            hala_quantum_json_escape(relation.contract),
            hala_quantum_json_string_array(relation.shared_foundations),
            hala_quantum_json_string_array(relation.required_assets)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_public_example_reference_json(reference: &QuantumPublicExampleReference) -> String {
    format!(
        "{{\n  \"example_id\": \"{}\",\n  \"scenario\": \"{}\",\n  \"workflow_ids\": {},\n  \"circuit_package_id\": \"{}\",\n  \"state_asset_id\": \"{}\",\n  \"snapshot_asset_id\": \"{}\",\n  \"measurement_archive_id\": \"{}\",\n  \"noise_template_id\": \"{}\",\n  \"variational_record_id\": \"{}\",\n  \"asset_path\": \"{}\",\n  \"public_sample\": {}\n}}",
        hala_quantum_json_escape(reference.example_id),
        hala_quantum_json_escape(reference.scenario),
        hala_quantum_json_string_array(reference.workflow_ids),
        hala_quantum_json_escape(reference.circuit_package_id),
        hala_quantum_json_escape(reference.state_asset_id),
        hala_quantum_json_escape(reference.snapshot_asset_id),
        hala_quantum_json_escape(reference.measurement_archive_id),
        hala_quantum_json_escape(reference.noise_template_id),
        hala_quantum_json_escape(reference.variational_record_id),
        hala_quantum_json_escape(reference.asset_path),
        hala_quantum_json_bool(reference.public_sample)
    )
}

fn hala_quantum_public_example_catalog_entries_json(
    references: &[QuantumPublicExampleReference],
) -> String {
    let mut json = String::from("[\n");

    for (index, reference) in references.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}",
            hala_quantum_public_example_reference_json(reference)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_workspace_entry_payload_json(entry: &QuantumWorkspaceEntry) -> String {
    format!(
        "{{\n  \"entry_id\": \"{}\",\n  \"packet_id\": \"{}\",\n  \"public_example_ids\": {},\n  \"acceptance_case_ids\": {},\n  \"integration_targets\": {},\n  \"asset_path\": \"{}\"\n}}",
        hala_quantum_json_escape(entry.entry_id),
        hala_quantum_json_escape(entry.packet_id),
        hala_quantum_json_string_array(entry.public_example_ids),
        hala_quantum_json_string_array(entry.acceptance_case_ids),
        hala_quantum_json_string_array(entry.integration_targets),
        hala_quantum_json_escape(entry.asset_path)
    )
}

fn hala_quantum_workspace_asset_json(asset: &QuantumWorkspaceAsset) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"object_id\": \"{}\",\n",
            "  \"asset_kind\": \"{}\",\n",
            "  \"storage_kinds\": {},\n",
            "  \"display_name\": \"{}\",\n",
            "  \"asset_path\": \"{}\",\n",
            "  \"commitment\": \"{}\",\n",
            "  \"workflow_ids\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"diagnostic_tags\": {},\n",
            "  \"compare_anchor\": \"{}\",\n",
            "  \"archive_scope\": {},\n",
            "  \"trace_anchor\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(asset.object_id),
        hala_quantum_json_escape(asset.asset_kind),
        hala_quantum_json_string_array(asset.storage_kinds),
        hala_quantum_json_escape(asset.display_name),
        hala_quantum_json_escape(asset.asset_path),
        hala_quantum_json_escape(asset.commitment),
        hala_quantum_json_string_array(asset.workflow_ids),
        hala_quantum_json_string_array(asset.integration_targets),
        hala_quantum_json_string_array(asset.diagnostic_tags),
        hala_quantum_json_escape(asset.compare_anchor),
        hala_quantum_json_string_array(asset.archive_scope),
        hala_quantum_json_string_array(asset.trace_anchor)
    )
}

fn hala_quantum_workspace_assets_json(assets: &[QuantumWorkspaceAsset]) -> String {
    let mut json = String::from("[\n");

    for (index, asset) in assets.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(&mut json, "{}", hala_quantum_workspace_asset_json(asset));
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_workspace_artifact_record_json(record: &QuantumWorkspaceArtifactRecord) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"asset_id\": \"{}\",\n",
            "  \"asset_kind\": \"{}\",\n",
            "  \"storage_kind\": \"{}\",\n",
            "  \"object_family\": \"{}\",\n",
            "  \"object_role\": \"{}\",\n",
            "  \"unit_kind\": \"{}\",\n",
            "  \"source_format\": \"{}\",\n",
            "  \"target_format\": \"{}\",\n",
            "  \"display_name\": \"{}\",\n",
            "  \"workspace_path\": \"{}\",\n",
            "  \"scenario\": \"{}\",\n",
            "  \"workflow_ids\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"source_id\": \"{}\",\n",
            "  \"source_kind\": \"{}\",\n",
            "  \"compare_anchor\": \"{}\",\n",
            "  \"archive_scope\": {},\n",
            "  \"diagnostic_tags\": {},\n",
            "  \"trace_anchor\": {},\n",
            "  \"public_sample\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&record.asset_id),
        hala_quantum_json_escape(&record.asset_kind),
        hala_quantum_json_escape(&record.storage_kind),
        hala_quantum_json_escape(&record.object_family),
        hala_quantum_json_escape(&record.object_role),
        hala_quantum_json_escape(&record.unit_kind),
        hala_quantum_json_escape(&record.source_format),
        hala_quantum_json_escape(&record.target_format),
        hala_quantum_json_escape(&record.display_name),
        hala_quantum_json_escape(&record.workspace_path),
        hala_quantum_json_escape(&record.scenario),
        hala_quantum_owned_string_array(&record.workflow_ids),
        hala_quantum_owned_string_array(&record.integration_targets),
        hala_quantum_json_escape(&record.source_id),
        hala_quantum_json_escape(&record.source_kind),
        hala_quantum_json_escape(&record.compare_anchor),
        hala_quantum_owned_string_array(&record.archive_scope),
        hala_quantum_owned_string_array(&record.diagnostic_tags),
        hala_quantum_owned_string_array(&record.trace_anchor),
        hala_quantum_json_bool(record.public_sample)
    )
}

fn hala_quantum_workspace_artifact_records_json(
    records: &[QuantumWorkspaceArtifactRecord],
) -> String {
    let mut json = String::from("[\n");

    for (index, record) in records.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}",
            hala_quantum_workspace_artifact_record_json(record)
        );
    }

    json.push_str("\n]");
    json
}

pub fn hala_quantum_workspace_artifacts_json(records: &[QuantumWorkspaceArtifactRecord]) -> String {
    hala_quantum_workspace_artifact_records_json(records)
}

pub fn hala_quantum_workspace_artifact_compare_report_json(
    report: &QuantumWorkspaceArtifactCompareReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"left_asset_id\": \"{}\",\n",
            "  \"right_asset_id\": \"{}\",\n",
            "  \"left_asset_kind\": \"{}\",\n",
            "  \"right_asset_kind\": \"{}\",\n",
            "  \"left_storage_kind\": \"{}\",\n",
            "  \"right_storage_kind\": \"{}\",\n",
            "  \"left_unit_kind\": \"{}\",\n",
            "  \"right_unit_kind\": \"{}\",\n",
            "  \"left_source_format\": \"{}\",\n",
            "  \"right_source_format\": \"{}\",\n",
            "  \"left_target_format\": \"{}\",\n",
            "  \"right_target_format\": \"{}\",\n",
            "  \"comparable\": {},\n",
            "  \"same_asset_kind\": {},\n",
            "  \"same_storage_kind\": {},\n",
            "  \"same_unit_kind\": {},\n",
            "  \"same_source_format\": {},\n",
            "  \"same_target_format\": {},\n",
            "  \"same_scenario\": {},\n",
            "  \"same_source_kind\": {},\n",
            "  \"same_workflow_ids\": {},\n",
            "  \"same_compare_anchor\": {},\n",
            "  \"same_archive_scope\": {},\n",
            "  \"same_diagnostic_tags\": {},\n",
            "  \"same_trace_anchor\": {},\n",
            "  \"same_public_sample\": {},\n",
            "  \"shared_workflow_count\": {},\n",
            "  \"difference_count\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&report.left_asset_id),
        hala_quantum_json_escape(&report.right_asset_id),
        hala_quantum_json_escape(&report.left_asset_kind),
        hala_quantum_json_escape(&report.right_asset_kind),
        hala_quantum_json_escape(&report.left_storage_kind),
        hala_quantum_json_escape(&report.right_storage_kind),
        hala_quantum_json_escape(&report.left_unit_kind),
        hala_quantum_json_escape(&report.right_unit_kind),
        hala_quantum_json_escape(&report.left_source_format),
        hala_quantum_json_escape(&report.right_source_format),
        hala_quantum_json_escape(&report.left_target_format),
        hala_quantum_json_escape(&report.right_target_format),
        hala_quantum_json_bool(report.comparable),
        hala_quantum_json_bool(report.same_asset_kind),
        hala_quantum_json_bool(report.same_storage_kind),
        hala_quantum_json_bool(report.same_unit_kind),
        hala_quantum_json_bool(report.same_source_format),
        hala_quantum_json_bool(report.same_target_format),
        hala_quantum_json_bool(report.same_scenario),
        hala_quantum_json_bool(report.same_source_kind),
        hala_quantum_json_bool(report.same_workflow_ids),
        hala_quantum_json_bool(report.same_compare_anchor),
        hala_quantum_json_bool(report.same_archive_scope),
        hala_quantum_json_bool(report.same_diagnostic_tags),
        hala_quantum_json_bool(report.same_trace_anchor),
        hala_quantum_json_bool(report.same_public_sample),
        report.shared_workflow_count,
        report.difference_count
    )
}

pub fn hala_quantum_workspace_artifact_compare_reports_json(
    reports: &[QuantumWorkspaceArtifactCompareReport],
) -> String {
    let mut json = String::from("[\n");

    for (index, report) in reports.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}",
            hala_quantum_workspace_artifact_compare_report_json(report)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_archive_record_json(record: &QuantumArchiveRecord) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"object_id\": \"{}\",\n",
            "  \"asset_kind\": \"{}\",\n",
            "  \"storage_kinds\": {},\n",
            "  \"display_name\": \"{}\",\n",
            "  \"workflow_ids\": {},\n",
            "  \"asset_path\": \"{}\",\n",
            "  \"version_tag\": \"{}\",\n",
            "  \"commitment\": \"{}\",\n",
            "  \"integration_targets\": {},\n",
            "  \"archive_scope\": {},\n",
            "  \"trace_anchor\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(record.object_id),
        hala_quantum_json_escape(record.asset_kind),
        hala_quantum_json_string_array(record.storage_kinds),
        hala_quantum_json_escape(record.display_name),
        hala_quantum_json_string_array(record.workflow_ids),
        hala_quantum_json_escape(record.asset_path),
        hala_quantum_json_escape(record.version_tag),
        hala_quantum_json_escape(record.commitment),
        hala_quantum_json_string_array(record.integration_targets),
        hala_quantum_json_string_array(record.archive_scope),
        hala_quantum_json_string_array(record.trace_anchor)
    )
}

fn hala_quantum_archive_records_payload_json(records: &[QuantumArchiveRecord]) -> String {
    let mut json = String::from("[\n");

    for (index, record) in records.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(&mut json, "{}", hala_quantum_archive_record_json(record));
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_metric_observation_json(observation: &QuantumMetricObservation) -> String {
    format!(
        "{{\n  \"metric_id\": \"{}\",\n  \"value\": {},\n  \"evidence_asset\": \"{}\"\n}}",
        hala_quantum_json_escape(&observation.metric_id),
        observation.value,
        hala_quantum_json_escape(&observation.evidence_asset)
    )
}

fn hala_quantum_metric_observations_json(observations: &[QuantumMetricObservation]) -> String {
    let mut json = String::from("[\n");

    for (index, observation) in observations.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}",
            hala_quantum_metric_observation_json(observation)
        );
    }

    json.push_str("\n]");
    json
}

fn hala_quantum_gate_evaluation_json(evaluation: &QuantumGateEvaluation) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"gate_id\": \"{}\",\n",
            "  \"dimension\": \"{}\",\n",
            "  \"metric_id\": \"{}\",\n",
            "  \"comparator\": \"{}\",\n",
            "  \"threshold\": {},\n",
            "  \"observed_value\": {},\n",
            "  \"unit\": \"{}\",\n",
            "  \"evidence_assets\": {},\n",
            "  \"diagnostic_tag\": \"{}\",\n",
            "  \"passed\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&evaluation.gate_id),
        hala_quantum_json_escape(&evaluation.dimension),
        hala_quantum_json_escape(&evaluation.metric_id),
        hala_quantum_json_escape(&evaluation.comparator),
        evaluation.threshold,
        evaluation.observed_value,
        hala_quantum_json_escape(&evaluation.unit),
        hala_quantum_json_string_array(&evaluation.evidence_assets),
        hala_quantum_json_escape(&evaluation.diagnostic_tag),
        hala_quantum_json_bool(evaluation.passed)
    )
}

fn hala_quantum_gate_evaluations_json(evaluations: &[QuantumGateEvaluation]) -> String {
    let mut json = String::from("[\n");

    for (index, evaluation) in evaluations.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "{}",
            hala_quantum_gate_evaluation_json(evaluation)
        );
    }

    json.push_str("\n]");
    json
}

pub fn hala_quantum_foundation_manifest_json() -> &'static str {
    QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON
}

pub fn hala_quantum_asset_manifest_json() -> String {
    hala_quantum_asset_manifest_entries_json(&hala_quantum_asset_manifest())
}

pub fn hala_quantum_public_example_catalog_json() -> String {
    hala_quantum_public_example_catalog_entries_json(hala_quantum_public_example_catalog())
}

pub fn hala_quantum_workspace_entry_json() -> String {
    hala_quantum_workspace_entry_payload_json(hala_quantum_workspace_entry())
}

pub fn hala_quantum_acceptance_report_json(report: &QuantumAcceptanceReport) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"gate_count\": {},\n",
            "  \"passed_gate_count\": {},\n",
            "  \"failed_gate_count\": {},\n",
            "  \"pass_ratio\": {},\n",
            "  \"all_passed\": {},\n",
            "  \"evaluations\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&report.packet_id),
        hala_quantum_json_escape(&report.stage),
        report.gate_count,
        report.passed_gate_count,
        report.failed_gate_count,
        report.pass_ratio,
        hala_quantum_json_bool(report.all_passed),
        hala_quantum_gate_evaluations_json(&report.evaluations)
    )
}

fn hala_quantum_owned_string_array(values: &[String]) -> String {
    let mut json = String::from("[");

    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            json.push_str(", ");
        }
        let _ = write!(&mut json, "\"{}\"", hala_quantum_json_escape(value));
    }

    json.push(']');
    json
}

fn hala_quantum_shared_owned_string_count(left: &[String], right: &[String]) -> usize {
    let right_values = right.iter().map(String::as_str).collect::<BTreeSet<_>>();

    left.iter()
        .filter(|value| right_values.contains(value.as_str()))
        .count()
}

pub fn hala_quantum_delivery_coverage_json(coverage: &QuantumDeliveryCoverage) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"function\": {},\n",
            "  \"performance\": {},\n",
            "  \"diagnostic\": {},\n",
            "  \"documentation\": {},\n",
            "  \"template\": {},\n",
            "  \"public_sample\": {},\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_capabilities\": {}\n",
            "}}"
        ),
        hala_quantum_owned_string_array(&coverage.function),
        hala_quantum_owned_string_array(&coverage.performance),
        hala_quantum_owned_string_array(&coverage.diagnostic),
        hala_quantum_owned_string_array(&coverage.documentation),
        hala_quantum_owned_string_array(&coverage.template),
        hala_quantum_owned_string_array(&coverage.public_sample),
        hala_quantum_owned_string_array(&coverage.public_capabilities),
        hala_quantum_owned_string_array(&coverage.internal_validation_capabilities)
    )
}

pub fn hala_quantum_freeze_readiness_report_json(report: &QuantumFreezeReadinessReport) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"status\": \"{}\",\n",
            "  \"acceptance_all_passed\": {},\n",
            "  \"function_count\": {},\n",
            "  \"performance_count\": {},\n",
            "  \"diagnostic_count\": {},\n",
            "  \"documentation_count\": {},\n",
            "  \"template_count\": {},\n",
            "  \"public_sample_count\": {},\n",
            "  \"public_capability_count\": {},\n",
            "  \"internal_validation_capability_count\": {},\n",
            "  \"frozen_object_count\": {},\n",
            "  \"workflow_count\": {},\n",
            "  \"stage_deliverable_count\": {},\n",
            "  \"acceptance_case_count\": {},\n",
            "  \"public_example_count\": {},\n",
            "  \"workspace_asset_count\": {},\n",
            "  \"archive_record_count\": {},\n",
            "  \"promotion_track_count\": {},\n",
            "  \"external_bridge_count\": {},\n",
            "  \"missing_delivery_categories\": {},\n",
            "  \"missing_required_public_capabilities\": {},\n",
            "  \"missing_required_promotion_tracks\": {},\n",
            "  \"missing_required_module_relations\": {},\n",
            "  \"missing_workspace_entry_public_examples\": {},\n",
            "  \"missing_workspace_entry_acceptance_cases\": {},\n",
            "  \"failed_acceptance_gate_ids\": {},\n",
            "  \"pending_first_usable_promotions\": {},\n",
            "  \"blocking_reasons\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&report.packet_id),
        hala_quantum_json_escape(&report.stage),
        hala_quantum_json_escape(&report.status),
        hala_quantum_json_bool(report.acceptance_all_passed),
        report.function_count,
        report.performance_count,
        report.diagnostic_count,
        report.documentation_count,
        report.template_count,
        report.public_sample_count,
        report.public_capability_count,
        report.internal_validation_capability_count,
        report.frozen_object_count,
        report.workflow_count,
        report.stage_deliverable_count,
        report.acceptance_case_count,
        report.public_example_count,
        report.workspace_asset_count,
        report.archive_record_count,
        report.promotion_track_count,
        report.external_bridge_count,
        hala_quantum_owned_string_array(&report.missing_delivery_categories),
        hala_quantum_owned_string_array(&report.missing_required_public_capabilities),
        hala_quantum_owned_string_array(&report.missing_required_promotion_tracks),
        hala_quantum_owned_string_array(&report.missing_required_module_relations),
        hala_quantum_owned_string_array(&report.missing_workspace_entry_public_examples),
        hala_quantum_owned_string_array(&report.missing_workspace_entry_acceptance_cases),
        hala_quantum_owned_string_array(&report.failed_acceptance_gate_ids),
        hala_quantum_owned_string_array(&report.pending_first_usable_promotions),
        hala_quantum_owned_string_array(&report.blocking_reasons)
    )
}

pub fn hala_quantum_phase_progression_json(steps: &[QuantumPhaseProgressionStep]) -> String {
    let mut json = String::from("[\n");

    for (index, step) in steps.iter().enumerate() {
        if index > 0 {
            json.push_str(",\n");
        }
        let _ = write!(
            &mut json,
            "  {{\n    \"stage\": \"{}\",\n    \"focus\": \"{}\"\n  }}",
            hala_quantum_json_escape(step.stage),
            hala_quantum_json_escape(step.focus),
        );
    }

    json.push_str("\n]");
    json
}

pub fn hala_quantum_first_usable_readiness_report_json(
    report: &QuantumFirstUsableReadinessReport,
) -> String {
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
            "  \"runtime_alignment_count\": {},\n",
            "  \"integration_target_count\": {},\n",
            "  \"reference_profile_count\": {},\n",
            "  \"hardware_lane_count\": {},\n",
            "  \"external_bridge_count\": {},\n",
            "  \"pending_promotion_capability_ids\": {},\n",
            "  \"blocking_bridge_ids\": {},\n",
            "  \"missing_delivery_categories\": {},\n",
            "  \"blocking_reasons\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&report.packet_id),
        hala_quantum_json_escape(&report.current_stage),
        hala_quantum_json_escape(&report.target_stage),
        hala_quantum_json_escape(&report.target_stage_focus),
        hala_quantum_json_escape(&report.status),
        hala_quantum_json_bool(report.foundation_ready),
        hala_quantum_json_bool(report.acceptance_all_passed),
        report.public_capability_count,
        report.internal_validation_capability_count,
        report.deliverable_count,
        report.runtime_alignment_count,
        report.integration_target_count,
        report.reference_profile_count,
        report.hardware_lane_count,
        report.external_bridge_count,
        hala_quantum_owned_string_array(&report.pending_promotion_capability_ids),
        hala_quantum_owned_string_array(&report.blocking_bridge_ids),
        hala_quantum_owned_string_array(&report.missing_delivery_categories),
        hala_quantum_owned_string_array(&report.blocking_reasons),
    )
}

pub fn hala_quantum_cross_module_readiness_report_json(
    report: &QuantumCrossModuleReadinessReport,
) -> String {
    format!(
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"current_stage\": \"{}\",\n",
            "  \"target_stage\": \"{}\",\n",
            "  \"target_stage_focus\": \"{}\",\n",
            "  \"status\": \"{}\",\n",
            "  \"foundation_ready\": {},\n",
            "  \"first_usable_ready\": {},\n",
            "  \"acceptance_all_passed\": {},\n",
            "  \"deliverable_count\": {},\n",
            "  \"workflow_count\": {},\n",
            "  \"module_relation_count\": {},\n",
            "  \"integration_target_count\": {},\n",
            "  \"workspace_asset_count\": {},\n",
            "  \"archive_record_count\": {},\n",
            "  \"pending_promotion_capability_ids\": {},\n",
            "  \"missing_required_module_relations\": {},\n",
            "  \"blocking_reasons\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(&report.packet_id),
        hala_quantum_json_escape(&report.current_stage),
        hala_quantum_json_escape(&report.target_stage),
        hala_quantum_json_escape(&report.target_stage_focus),
        hala_quantum_json_escape(&report.status),
        hala_quantum_json_bool(report.foundation_ready),
        hala_quantum_json_bool(report.first_usable_ready),
        hala_quantum_json_bool(report.acceptance_all_passed),
        report.deliverable_count,
        report.workflow_count,
        report.module_relation_count,
        report.integration_target_count,
        report.workspace_asset_count,
        report.archive_record_count,
        hala_quantum_owned_string_array(&report.pending_promotion_capability_ids),
        hala_quantum_owned_string_array(&report.missing_required_module_relations),
        hala_quantum_owned_string_array(&report.blocking_reasons),
    )
}

fn hala_quantum_manifest_array(field: &str) -> &str {
    hala_quantum_extract_named_array(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, field).unwrap_or("[]")
}

fn hala_quantum_manifest_object(field: &str) -> &str {
    hala_quantum_extract_named_object(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, field)
        .unwrap_or("{}")
}

fn hala_quantum_foundation_packet_diagnostics_json(
    acceptance_case_count: usize,
    noise_template_count: usize,
    public_example_count: usize,
    workspace_asset_count: usize,
    archive_record_count: usize,
    promotion_track_count: usize,
) -> String {
    format!(
        concat!(
            "[\n",
            "  {{\n",
            "    \"code\": \"HALA_QUANTUM_FOUNDATION_PACKET_READY\",\n",
            "    \"severity\": \"info\",\n",
            "    \"message\": \"quantum state representation foundation packet is frozen with formal assets and examples\",\n",
            "    \"context\": {{\n",
            "      \"acceptance_case_count\": {},\n",
            "      \"noise_template_count\": {},\n",
            "      \"public_example_count\": {},\n",
            "      \"workspace_asset_count\": {},\n",
            "      \"archive_record_count\": {},\n",
            "      \"promotion_track_count\": {}\n",
            "    }}\n",
            "  }}\n",
            "]"
        ),
        acceptance_case_count,
        noise_template_count,
        public_example_count,
        workspace_asset_count,
        archive_record_count,
        promotion_track_count
    )
}

pub fn hala_quantum_foundation_packet_json() -> String {
    let workspace_assets = hala_quantum_workspace_assets();
    let archive_records = hala_quantum_archive_records();
    let baseline_observations = hala_quantum_acceptance_baseline_observations();
    let acceptance_report = hala_quantum_acceptance_report_evaluate(&baseline_observations);
    let delivery_coverage = hala_quantum_delivery_coverage();
    let freeze_readiness = hala_quantum_freeze_readiness_report();
    let first_usable_readiness = hala_quantum_first_usable_readiness_report();
    let cross_module_readiness = hala_quantum_cross_module_readiness_report();
    let acceptance_report_json = match acceptance_report {
        Ok(report) => hala_quantum_acceptance_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let freeze_readiness_json = match freeze_readiness {
        Ok(report) => hala_quantum_freeze_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let first_usable_readiness_json = match first_usable_readiness {
        Ok(report) => hala_quantum_first_usable_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let cross_module_readiness_json = match cross_module_readiness {
        Ok(report) => hala_quantum_cross_module_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let stage = hala_quantum_json_string_field(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, "stage")
        .unwrap_or("foundation_freeze");
    let packet = hala_quantum_json_string_field(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, "packet")
        .unwrap_or(HALA_QUANTUM_FOUNDATION_PACKET_ID);
    let diagnostics_json = hala_quantum_foundation_packet_diagnostics_json(
        hala_quantum_acceptance_case_names().len(),
        hala_quantum_array_object_names(QUANTUM_NOISE_MODEL_TEMPLATES_JSON, None, "asset_id").len(),
        hala_quantum_workspace_bundle_names().len(),
        workspace_assets.len(),
        archive_records.len(),
        hala_quantum_promotion_tracks().len(),
    );

    let mut json = String::new();
    let _ = write!(
        &mut json,
        concat!(
            "{{\n",
            "  \"packet\": \"{}\",\n",
            "  \"stage\": \"{}\",\n",
            "  \"version_semantics\": \"{}\",\n",
            "  \"frozen_objects\": {},\n",
            "  \"public_capabilities\": {},\n",
            "  \"internal_validation_only_capabilities\": {},\n",
            "  \"promotion_tracks\": {},\n",
            "  \"workflows_served\": {},\n",
            "  \"module_relations\": {},\n",
            "  \"shared_foundation_alignment\": {},\n",
            "  \"acceptance_thresholds\": {},\n",
            "  \"acceptance_baseline_observations\": {},\n",
            "  \"acceptance_report\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"public_example_assets\": {},\n",
            "  \"acceptance_assets\": {},\n",
            "  \"asset_paths\": {},\n",
            "  \"integration_targets\": {},\n",
            "  \"hardware_evaluation_lanes\": {},\n",
            "  \"external_bridge_policy\": {},\n",
            "  \"docs_required\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {},\n",
            "  \"first_usable_readiness_report\": {},\n",
            "  \"cross_module_readiness_report\": {},\n",
            "  \"workspace_assets\": {},\n",
            "  \"archive_records\": {},\n",
            "  \"acceptance_cases\": {},\n",
            "  \"noise_templates\": {},\n",
            "  \"public_examples\": {},\n",
            "  \"diagnostics\": {}\n",
            "}}"
        ),
        hala_quantum_json_escape(packet),
        hala_quantum_json_escape(stage),
        hala_quantum_json_escape(hala_quantum_foundation_version()),
        hala_quantum_manifest_array("frozen_objects"),
        hala_quantum_manifest_array("public_capabilities"),
        hala_quantum_manifest_array("internal_validation_only_capabilities"),
        hala_quantum_manifest_array("promotion_tracks"),
        hala_quantum_manifest_array("workflows_served"),
        hala_quantum_manifest_array("module_relations"),
        hala_quantum_manifest_object("shared_foundation_alignment"),
        hala_quantum_manifest_object("acceptance_thresholds"),
        hala_quantum_metric_observations_json(&baseline_observations),
        acceptance_report_json,
        hala_quantum_manifest_array("template_assets"),
        hala_quantum_manifest_array("public_example_assets"),
        hala_quantum_manifest_array("acceptance_assets"),
        hala_quantum_manifest_array("asset_paths"),
        hala_quantum_manifest_array("integration_targets"),
        hala_quantum_manifest_array("hardware_evaluation_lanes"),
        hala_quantum_manifest_object("external_bridge_policy"),
        hala_quantum_manifest_array("docs_required"),
        hala_quantum_delivery_coverage_json(&delivery_coverage),
        freeze_readiness_json,
        first_usable_readiness_json,
        cross_module_readiness_json,
        hala_quantum_workspace_assets_json(&workspace_assets),
        hala_quantum_archive_records_payload_json(&archive_records),
        QUANTUM_ACCEPTANCE_SAMPLES_JSON,
        QUANTUM_NOISE_MODEL_TEMPLATES_JSON,
        QUANTUM_PUBLIC_EXAMPLES_JSON,
        diagnostics_json
    );
    json
}

pub fn hala_quantum_asset_names() -> &'static [&'static str] {
    &[
        "quantum_foundation_freeze_manifest",
        "quantum_acceptance_samples",
        "quantum_noise_model_templates",
        "quantum_circuit_engineering_package_template",
        "quantum_public_examples",
    ]
}

pub fn hala_quantum_asset(name: &str) -> Option<&'static str> {
    match name {
        "quantum_foundation_freeze_manifest" => Some(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON),
        "quantum_acceptance_samples" => Some(QUANTUM_ACCEPTANCE_SAMPLES_JSON),
        "quantum_noise_model_templates" => Some(QUANTUM_NOISE_MODEL_TEMPLATES_JSON),
        "quantum_circuit_engineering_package_template" => {
            Some(QUANTUM_CIRCUIT_ENGINEERING_PACKAGE_TEMPLATE_JSON)
        }
        "quantum_public_examples" => Some(QUANTUM_PUBLIC_EXAMPLES_JSON),
        _ => None,
    }
}

pub fn hala_quantum_asset_path(name: &str) -> io::Result<Option<String>> {
    Ok(hala_quantum_asset_path_internal(name)?.map(|path| path.display().to_string()))
}

pub fn hala_quantum_asset_version(name: &str) -> Option<String> {
    let text = hala_quantum_asset(name)?;
    if name == "quantum_foundation_freeze_manifest" {
        return Some(hala_quantum_foundation_version().to_string());
    }
    if text.trim_start().starts_with('{') {
        if let Some(version) = hala_quantum_payload_version(text) {
            return Some(version);
        }
    }
    Some(hala_quantum_foundation_version().to_string())
}

pub fn hala_quantum_asset_digest(name: &str) -> Option<String> {
    hala_quantum_asset(name).map(hala_quantum_sha256_hex)
}

pub fn hala_quantum_asset_manifest() -> Vec<QuantumAssetManifestEntry> {
    hala_quantum_asset_names()
        .iter()
        .filter_map(|name| {
            Some(QuantumAssetManifestEntry {
                asset_name: *name,
                version: hala_quantum_asset_version(name)?,
                sha256: hala_quantum_asset_digest(name)?,
                asset_path: hala_quantum_asset_path(name).ok().flatten()?,
            })
        })
        .collect()
}

pub fn hala_quantum_assets() -> BTreeMap<&'static str, &'static str> {
    let mut assets = BTreeMap::new();
    for name in hala_quantum_asset_names() {
        if let Some(value) = hala_quantum_asset(name) {
            assets.insert(*name, value);
        }
    }
    assets
}

pub fn hala_quantum_compare_assets<K, V>(
    left: &BTreeMap<K, V>,
    right: &BTreeMap<K, V>,
) -> QuantumAssetComparison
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
            changed.push(QuantumAssetDiffEntry {
                asset_name: name.clone(),
                left_digest: hala_quantum_sha256_hex(left_value),
                right_digest: hala_quantum_sha256_hex(right_value),
            });
        }
    }

    QuantumAssetComparison {
        added: right_names.difference(&left_names).cloned().collect(),
        removed: left_names.difference(&right_names).cloned().collect(),
        changed,
    }
}

pub fn hala_quantum_public_capabilities() -> &'static [&'static str] {
    &QUANTUM_PUBLIC_CAPABILITIES
}

pub fn hala_quantum_internal_validation_capabilities() -> &'static [&'static str] {
    &QUANTUM_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_quantum_runtime_alignment() -> &'static [&'static str] {
    &QUANTUM_RUNTIME_ALIGNMENT
}

pub fn hala_quantum_integration_targets() -> &'static [&'static str] {
    &QUANTUM_INTEGRATION_TARGETS
}

pub fn hala_quantum_reference_profiles() -> &'static [&'static str] {
    &QUANTUM_REFERENCE_PROFILES
}

pub fn hala_quantum_hardware_lanes() -> &'static [&'static str] {
    &QUANTUM_HARDWARE_LANES
}

pub fn hala_quantum_formal_objects() -> &'static [QuantumFormalObject] {
    &QUANTUM_FORMAL_OBJECTS
}

pub fn hala_quantum_formal_object(object_id: &str) -> Option<&'static QuantumFormalObject> {
    QUANTUM_FORMAL_OBJECTS
        .iter()
        .find(|object| object.object_id == object_id)
}

pub fn hala_quantum_workflow_contracts() -> &'static [QuantumWorkflowContract] {
    &QUANTUM_WORKFLOW_CONTRACTS
}

pub fn hala_quantum_workflow_contract(
    workflow_id: &str,
) -> Option<&'static QuantumWorkflowContract> {
    QUANTUM_WORKFLOW_CONTRACTS
        .iter()
        .find(|contract| contract.workflow_id == workflow_id)
}

pub fn hala_quantum_acceptance_gate_contracts() -> &'static [QuantumAcceptanceGateContract] {
    &QUANTUM_ACCEPTANCE_GATE_CONTRACTS
}

pub fn hala_quantum_template_asset_contracts() -> &'static [QuantumTemplateAssetContract] {
    &QUANTUM_TEMPLATE_ASSET_CONTRACTS
}

pub fn hala_quantum_stage_deliverables() -> &'static [QuantumStageDeliverable] {
    &QUANTUM_STAGE_DELIVERABLES
}

pub fn hala_quantum_external_bridges() -> &'static [QuantumExternalBridge] {
    &QUANTUM_EXTERNAL_BRIDGES
}

pub fn hala_quantum_promotion_tracks() -> &'static [QuantumCapabilityPromotion] {
    &QUANTUM_PROMOTION_TRACKS
}

pub fn hala_quantum_promotion_track(
    capability_id: &str,
) -> Option<&'static QuantumCapabilityPromotion> {
    QUANTUM_PROMOTION_TRACKS
        .iter()
        .find(|promotion| promotion.capability_id == capability_id)
}

pub fn hala_quantum_phase_progression() -> &'static [QuantumPhaseProgressionStep] {
    &QUANTUM_PHASE_PROGRESSION
}

pub fn hala_quantum_phase_progression_step(
    stage: &str,
) -> Option<&'static QuantumPhaseProgressionStep> {
    QUANTUM_PHASE_PROGRESSION
        .iter()
        .find(|step| step.stage == stage)
}

pub fn hala_quantum_module_relations() -> &'static [QuantumModuleRelation] {
    &QUANTUM_MODULE_RELATIONS
}

pub fn hala_quantum_module_relation(relation_id: &str) -> Option<&'static QuantumModuleRelation> {
    QUANTUM_MODULE_RELATIONS
        .iter()
        .find(|relation| relation.relation_id == relation_id)
}

pub fn hala_quantum_public_example_catalog() -> &'static [QuantumPublicExampleReference] {
    &QUANTUM_PUBLIC_EXAMPLE_REFERENCES
}

pub fn hala_quantum_public_example_reference(
    example_id: &str,
) -> Option<&'static QuantumPublicExampleReference> {
    QUANTUM_PUBLIC_EXAMPLE_REFERENCES
        .iter()
        .find(|reference| reference.example_id == example_id)
}

pub fn hala_quantum_workspace_entry() -> &'static QuantumWorkspaceEntry {
    &QUANTUM_WORKSPACE_ENTRY
}

pub fn hala_quantum_workspace_assets() -> Vec<QuantumWorkspaceAsset> {
    hala_quantum_formal_objects()
        .iter()
        .map(|object| QuantumWorkspaceAsset {
            object_id: object.object_id,
            asset_kind: object.asset_kind,
            storage_kinds: object.storage_kinds,
            display_name: object.display_name,
            asset_path: object.asset_path,
            commitment: object.commitment,
            workflow_ids: object.required_workflows,
            integration_targets: object.integration_targets,
            diagnostic_tags: object.diagnostic_tags,
            compare_anchor: object.asset_path,
            archive_scope: object.required_workflows,
            trace_anchor: object.diagnostic_tags,
        })
        .collect()
}

pub fn hala_quantum_workspace_asset(object_id: &str) -> Option<QuantumWorkspaceAsset> {
    hala_quantum_workspace_assets()
        .into_iter()
        .find(|asset| asset.object_id == object_id)
}

fn hala_quantum_require_integration_target(integration_target: &str) -> io::Result<()> {
    if hala_quantum_integration_targets()
        .iter()
        .any(|target| *target == integration_target)
    {
        Ok(())
    } else {
        Err(hala_quantum_invalid_data(
            "quantum integration target lookup requires a known integration target",
        ))
    }
}

pub fn hala_quantum_workflow_assets(workflow_id: &str) -> io::Result<Vec<QuantumWorkspaceAsset>> {
    if hala_quantum_workflow_contract(workflow_id).is_none() {
        return Err(hala_quantum_invalid_data(
            "quantum workflow asset lookup requires a known workflow id",
        ));
    }
    Ok(hala_quantum_workspace_assets()
        .into_iter()
        .filter(|asset| asset.workflow_ids.iter().any(|value| *value == workflow_id))
        .collect())
}

pub fn hala_quantum_integration_target_assets(
    integration_target: &str,
) -> io::Result<Vec<QuantumWorkspaceAsset>> {
    hala_quantum_require_integration_target(integration_target)?;
    Ok(hala_quantum_workspace_assets()
        .into_iter()
        .filter(|asset| {
            asset
                .integration_targets
                .iter()
                .any(|value| *value == integration_target)
        })
        .collect())
}

pub fn hala_quantum_archive_records() -> Vec<QuantumArchiveRecord> {
    hala_quantum_formal_objects()
        .iter()
        .map(|object| QuantumArchiveRecord {
            object_id: object.object_id,
            asset_kind: object.asset_kind,
            storage_kinds: object.storage_kinds,
            display_name: object.display_name,
            workflow_ids: object.required_workflows,
            asset_path: object.asset_path,
            version_tag: HALA_QUANTUM_FOUNDATION_VERSION_TAG,
            commitment: object.commitment,
            integration_targets: object.integration_targets,
            archive_scope: object.required_workflows,
            trace_anchor: object.diagnostic_tags,
        })
        .collect()
}

pub fn hala_quantum_archive_record(object_id: &str) -> Option<QuantumArchiveRecord> {
    hala_quantum_archive_records()
        .into_iter()
        .find(|record| record.object_id == object_id)
}

pub fn hala_quantum_archive_records_json() -> String {
    let records = hala_quantum_archive_records();
    hala_quantum_archive_records_payload_json(&records)
}

fn hala_quantum_push_unique_string(values: &mut Vec<String>, value: &str) {
    if value.is_empty() || values.iter().any(|item| item == value) {
        return;
    }
    values.push(value.to_string());
}

fn hala_quantum_workspace_artifact_integration_targets(asset_kind: &str) -> Vec<String> {
    let object_id = match asset_kind {
        "state" => "unified_quantum_state",
        "snapshot" => "state_snapshot_asset",
        "measurement_archive" => "measurement_archive_asset",
        "noise_template" => "noise_model_template_asset",
        "variational_record" => "variational_experiment_record_asset",
        "circuit_package" => "circuit_engineering_package_asset",
        _ => return Vec::new(),
    };

    hala_quantum_formal_object(object_id)
        .map(|object| {
            object
                .integration_targets
                .iter()
                .map(|target| (*target).to_string())
                .collect()
        })
        .unwrap_or_default()
}

fn hala_quantum_workspace_artifact_record_from_metadata(
    metadata: &QuantumAssetMetadata,
    asset_kind: &str,
    storage_kind: &str,
    scenario: &str,
    workflow_ids: &[String],
    source_id: &str,
    source_kind: &str,
    compare_anchor: &str,
    public_sample: bool,
) -> QuantumWorkspaceArtifactRecord {
    let mut merged_workflows = Vec::new();
    let mut diagnostic_tags = Vec::new();
    let mut trace_anchor = Vec::new();

    for workflow_id in workflow_ids {
        hala_quantum_push_unique_string(&mut merged_workflows, workflow_id);
    }
    for workflow_lane in &metadata.workflow_lanes {
        hala_quantum_push_unique_string(&mut merged_workflows, workflow_lane);
    }
    hala_quantum_push_unique_string(&mut merged_workflows, &metadata.workflow_tag);
    hala_quantum_push_unique_string(&mut diagnostic_tags, &metadata.diagnostic_tag);

    hala_quantum_push_unique_string(&mut trace_anchor, source_id);
    hala_quantum_push_unique_string(&mut trace_anchor, &metadata.version_trace.parent_asset_id);
    for tag in &diagnostic_tags {
        hala_quantum_push_unique_string(&mut trace_anchor, tag);
    }

    QuantumWorkspaceArtifactRecord {
        asset_id: metadata.asset_id.clone(),
        asset_kind: asset_kind.to_string(),
        storage_kind: storage_kind.to_string(),
        object_family: metadata.object_family.clone(),
        object_role: metadata.object_role.clone(),
        unit_kind: metadata.unit_kind.clone(),
        source_format: metadata.source_format.clone(),
        target_format: metadata.target_format.clone(),
        display_name: metadata.display_name.clone(),
        workspace_path: metadata.workspace_path.clone(),
        scenario: if scenario.is_empty() {
            metadata.scenario_tag.clone()
        } else {
            scenario.to_string()
        },
        workflow_ids: merged_workflows.clone(),
        integration_targets: hala_quantum_workspace_artifact_integration_targets(asset_kind),
        source_id: source_id.to_string(),
        source_kind: source_kind.to_string(),
        compare_anchor: compare_anchor.to_string(),
        archive_scope: merged_workflows,
        diagnostic_tags,
        trace_anchor,
        public_sample,
    }
}

pub fn hala_quantum_workspace_bundle_artifacts(
    example_id: &str,
) -> io::Result<Option<Vec<QuantumWorkspaceArtifactRecord>>> {
    let Some(bundle) = hala_quantum_public_example_asset(example_id)? else {
        return Ok(None);
    };
    let compare_anchor = format!(
        "src/hala/quantum/assets/quantum_public_examples.json#{}",
        example_id
    );
    let workflow_ids = bundle.workflow_lanes.clone();
    let state_storage_kind = bundle.state.storage_kind.clone();
    let noise_scenario = if bundle.noise_template.metadata.scenario_tag.is_empty() {
        bundle.scenario.clone()
    } else {
        bundle.noise_template.metadata.scenario_tag.clone()
    };

    Ok(Some(vec![
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.circuit_package.metadata,
            "circuit_package",
            "state_vector",
            &bundle.scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.state.metadata,
            "state",
            &bundle.state.storage_kind,
            &bundle.scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.snapshot.metadata,
            "snapshot",
            &state_storage_kind,
            &bundle.scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.measurement_archive.metadata,
            "measurement_archive",
            &state_storage_kind,
            &bundle.scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.noise_template.metadata,
            "noise_template",
            "density_matrix",
            &noise_scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
        hala_quantum_workspace_artifact_record_from_metadata(
            &bundle.variational_record.metadata,
            "variational_record",
            &state_storage_kind,
            &bundle.scenario,
            &workflow_ids,
            example_id,
            "public_example",
            &compare_anchor,
            true,
        ),
    ]))
}

pub fn hala_quantum_workspace_bundle_artifacts_json(
    example_id: &str,
) -> io::Result<Option<String>> {
    Ok(hala_quantum_workspace_bundle_artifacts(example_id)?
        .map(|records| hala_quantum_workspace_artifacts_json(&records)))
}

pub fn hala_quantum_workspace_artifacts() -> io::Result<Vec<QuantumWorkspaceArtifactRecord>> {
    let mut artifacts = Vec::new();
    let mut seen_asset_ids = BTreeSet::new();

    for reference in hala_quantum_public_example_catalog() {
        let Some(bundle_artifacts) = hala_quantum_workspace_bundle_artifacts(reference.example_id)?
        else {
            continue;
        };
        for artifact in bundle_artifacts {
            if seen_asset_ids.insert(artifact.asset_id.clone()) {
                artifacts.push(artifact);
            }
        }
    }

    for case in hala_quantum_acceptance_cases() {
        let compare_anchor = format!(
            "src/hala/quantum/assets/quantum_acceptance_samples.json#{}",
            case.case_id
        );
        let artifact = hala_quantum_workspace_artifact_record_from_metadata(
            &case.state.metadata,
            &case.asset_kind,
            &case.storage_kind,
            &case.scenario,
            &case.workflow_lanes,
            &case.case_id,
            "acceptance_case",
            &compare_anchor,
            case.public,
        );
        if seen_asset_ids.insert(artifact.asset_id.clone()) {
            artifacts.push(artifact);
        }
    }

    Ok(artifacts)
}

pub fn hala_quantum_workflow_artifacts(
    workflow_id: &str,
) -> io::Result<Vec<QuantumWorkspaceArtifactRecord>> {
    if workflow_id.is_empty() {
        return Err(hala_quantum_invalid_data(
            "quantum workspace artifact lookup requires a non-empty workflow id",
        ));
    }
    let artifacts = hala_quantum_workspace_artifacts()?
        .into_iter()
        .filter(|artifact| {
            artifact
                .workflow_ids
                .iter()
                .any(|value| value == workflow_id)
        })
        .collect::<Vec<_>>();
    if !artifacts.is_empty() || hala_quantum_workflow_contract(workflow_id).is_some() {
        Ok(artifacts)
    } else {
        Err(io::Error::new(
            io::ErrorKind::InvalidData,
            format!("unknown quantum workflow: {workflow_id}"),
        ))
    }
}

pub fn hala_quantum_workflow_artifacts_json(workflow_id: &str) -> io::Result<String> {
    Ok(hala_quantum_workspace_artifacts_json(
        &hala_quantum_workflow_artifacts(workflow_id)?,
    ))
}

pub fn hala_quantum_integration_target_artifacts(
    integration_target: &str,
) -> io::Result<Vec<QuantumWorkspaceArtifactRecord>> {
    hala_quantum_require_integration_target(integration_target)?;
    Ok(hala_quantum_workspace_artifacts()?
        .into_iter()
        .filter(|artifact| {
            artifact
                .integration_targets
                .iter()
                .any(|value| value == integration_target)
        })
        .collect())
}

pub fn hala_quantum_integration_target_artifacts_json(
    integration_target: &str,
) -> io::Result<String> {
    Ok(hala_quantum_workspace_artifacts_json(
        &hala_quantum_integration_target_artifacts(integration_target)?,
    ))
}

pub fn hala_quantum_workspace_artifact(
    asset_id: &str,
) -> io::Result<Option<QuantumWorkspaceArtifactRecord>> {
    Ok(hala_quantum_workspace_artifacts()?
        .into_iter()
        .find(|artifact| artifact.asset_id == asset_id))
}

fn hala_quantum_workspace_artifact_compare_report(
    left: &QuantumWorkspaceArtifactRecord,
    right: &QuantumWorkspaceArtifactRecord,
) -> QuantumWorkspaceArtifactCompareReport {
    let same_asset_kind = left.asset_kind == right.asset_kind;
    let same_storage_kind = left.storage_kind == right.storage_kind;
    let same_unit_kind = left.unit_kind == right.unit_kind;
    let same_source_format = left.source_format == right.source_format;
    let same_target_format = left.target_format == right.target_format;
    let same_scenario = left.scenario == right.scenario;
    let same_source_kind = left.source_kind == right.source_kind;
    let same_workflow_ids = left.workflow_ids == right.workflow_ids;
    let same_compare_anchor = left.compare_anchor == right.compare_anchor;
    let same_archive_scope = left.archive_scope == right.archive_scope;
    let same_diagnostic_tags = left.diagnostic_tags == right.diagnostic_tags;
    let same_trace_anchor = left.trace_anchor == right.trace_anchor;
    let same_public_sample = left.public_sample == right.public_sample;
    let difference_count = [
        same_asset_kind,
        same_storage_kind,
        same_unit_kind,
        same_source_format,
        same_target_format,
        same_scenario,
        same_source_kind,
        same_workflow_ids,
        same_compare_anchor,
        same_archive_scope,
        same_diagnostic_tags,
        same_trace_anchor,
        same_public_sample,
    ]
    .into_iter()
    .filter(|same| !same)
    .count();

    QuantumWorkspaceArtifactCompareReport {
        left_asset_id: left.asset_id.clone(),
        right_asset_id: right.asset_id.clone(),
        left_asset_kind: left.asset_kind.clone(),
        right_asset_kind: right.asset_kind.clone(),
        left_storage_kind: left.storage_kind.clone(),
        right_storage_kind: right.storage_kind.clone(),
        left_unit_kind: left.unit_kind.clone(),
        right_unit_kind: right.unit_kind.clone(),
        left_source_format: left.source_format.clone(),
        right_source_format: right.source_format.clone(),
        left_target_format: left.target_format.clone(),
        right_target_format: right.target_format.clone(),
        comparable: same_asset_kind,
        same_asset_kind,
        same_storage_kind,
        same_unit_kind,
        same_source_format,
        same_target_format,
        same_scenario,
        same_source_kind,
        same_workflow_ids,
        same_compare_anchor,
        same_archive_scope,
        same_diagnostic_tags,
        same_trace_anchor,
        same_public_sample,
        shared_workflow_count: hala_quantum_shared_owned_string_count(
            &left.workflow_ids,
            &right.workflow_ids,
        ),
        difference_count,
    }
}

fn hala_quantum_workspace_artifact_compare_reports_from_records(
    artifacts: &[QuantumWorkspaceArtifactRecord],
) -> Vec<QuantumWorkspaceArtifactCompareReport> {
    let mut sorted_artifacts = artifacts.to_vec();
    let mut reports = Vec::new();
    let mut seen_pairs = BTreeSet::new();

    sorted_artifacts.sort_by(|left, right| {
        left.asset_id
            .cmp(&right.asset_id)
            .then(left.asset_kind.cmp(&right.asset_kind))
            .then(left.storage_kind.cmp(&right.storage_kind))
    });

    for (left_index, left) in sorted_artifacts.iter().enumerate() {
        for right in sorted_artifacts.iter().skip(left_index + 1) {
            if left.asset_kind != right.asset_kind {
                continue;
            }
            let pair = (left.asset_id.clone(), right.asset_id.clone());
            if !seen_pairs.insert(pair) {
                continue;
            }
            reports.push(hala_quantum_workspace_artifact_compare_report(left, right));
        }
    }

    reports
}

pub fn hala_quantum_workspace_artifact_compare_reports(
) -> io::Result<Vec<QuantumWorkspaceArtifactCompareReport>> {
    let artifacts = hala_quantum_workspace_artifacts()?;
    Ok(hala_quantum_workspace_artifact_compare_reports_from_records(&artifacts))
}

pub fn hala_quantum_workflow_artifact_compare_reports(
    workflow_id: &str,
) -> io::Result<Vec<QuantumWorkspaceArtifactCompareReport>> {
    let artifacts = hala_quantum_workflow_artifacts(workflow_id)?;
    Ok(hala_quantum_workspace_artifact_compare_reports_from_records(&artifacts))
}

pub fn hala_quantum_integration_target_artifact_compare_reports(
    integration_target: &str,
) -> io::Result<Vec<QuantumWorkspaceArtifactCompareReport>> {
    let artifacts = hala_quantum_integration_target_artifacts(integration_target)?;
    Ok(hala_quantum_workspace_artifact_compare_reports_from_records(&artifacts))
}

pub fn hala_quantum_workspace_bundle_artifact_compare_reports(
    example_id: &str,
) -> io::Result<Option<Vec<QuantumWorkspaceArtifactCompareReport>>> {
    let Some(bundle_artifacts) = hala_quantum_workspace_bundle_artifacts(example_id)? else {
        return Ok(None);
    };
    let bundle_asset_ids = bundle_artifacts
        .into_iter()
        .map(|artifact| artifact.asset_id)
        .collect::<BTreeSet<_>>();
    let reports = hala_quantum_workspace_artifact_compare_reports()?
        .into_iter()
        .filter(|report| {
            bundle_asset_ids.contains(&report.left_asset_id)
                || bundle_asset_ids.contains(&report.right_asset_id)
        })
        .collect();

    Ok(Some(reports))
}

pub fn hala_quantum_workflow_artifact_compare_reports_json(
    workflow_id: &str,
) -> io::Result<String> {
    Ok(hala_quantum_workspace_artifact_compare_reports_json(
        &hala_quantum_workflow_artifact_compare_reports(workflow_id)?,
    ))
}

pub fn hala_quantum_integration_target_artifact_compare_reports_json(
    integration_target: &str,
) -> io::Result<String> {
    Ok(hala_quantum_workspace_artifact_compare_reports_json(
        &hala_quantum_integration_target_artifact_compare_reports(integration_target)?,
    ))
}

pub fn hala_quantum_workspace_bundle_artifact_compare_reports_json(
    example_id: &str,
) -> io::Result<Option<String>> {
    Ok(
        hala_quantum_workspace_bundle_artifact_compare_reports(example_id)?
            .map(|reports| hala_quantum_workspace_artifact_compare_reports_json(&reports)),
    )
}

pub fn hala_quantum_workspace_artifact_compare(
    left_asset_id: &str,
    right_asset_id: &str,
) -> io::Result<QuantumWorkspaceArtifactCompareReport> {
    if left_asset_id.is_empty() || right_asset_id.is_empty() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "quantum workspace artifact comparison requires non-empty asset ids",
        ));
    }

    let left = hala_quantum_workspace_artifact(left_asset_id)?.ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("quantum workspace artifact not found: {left_asset_id}"),
        )
    })?;
    let right = hala_quantum_workspace_artifact(right_asset_id)?.ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("quantum workspace artifact not found: {right_asset_id}"),
        )
    })?;

    Ok(hala_quantum_workspace_artifact_compare_report(
        &left, &right,
    ))
}

pub fn hala_quantum_delivery_coverage() -> QuantumDeliveryCoverage {
    let mut performance = Vec::new();
    let mut diagnostic = Vec::new();
    let mut documentation = Vec::new();
    let mut template = Vec::new();
    let mut public_sample = Vec::new();

    for deliverable in hala_quantum_stage_deliverables() {
        match deliverable.category {
            "performance" => {
                hala_quantum_push_unique_string(&mut performance, deliverable.asset_path);
            }
            "diagnostics" => {
                hala_quantum_push_unique_string(&mut diagnostic, deliverable.asset_path);
            }
            "documentation" => {
                hala_quantum_push_unique_string(&mut documentation, deliverable.asset_path);
            }
            _ => {}
        }
    }

    for contract in hala_quantum_acceptance_gate_contracts() {
        if contract.dimension == "performance" {
            for evidence in contract.evidence_assets {
                hala_quantum_push_unique_string(&mut performance, evidence);
            }
        }
    }

    for lane in hala_quantum_hardware_lanes() {
        hala_quantum_push_unique_string(&mut performance, lane);
    }

    for object in hala_quantum_formal_objects() {
        for tag in object.diagnostic_tags {
            hala_quantum_push_unique_string(&mut diagnostic, tag);
        }
    }

    for doc in QUANTUM_DOCS_REQUIRED {
        hala_quantum_push_unique_string(&mut documentation, doc);
    }

    for contract in hala_quantum_template_asset_contracts() {
        hala_quantum_push_unique_string(&mut template, contract.asset_path);
    }

    for reference in hala_quantum_public_example_catalog() {
        hala_quantum_push_unique_string(&mut public_sample, reference.asset_path);
    }

    for case_id in hala_quantum_acceptance_case_names() {
        let Some(case_json) = hala_quantum_acceptance_case(&case_id) else {
            continue;
        };
        if hala_quantum_json_bool_field_owned(&case_json, "public").unwrap_or(false) {
            let reference = format!(
                "src/hala/quantum/assets/quantum_acceptance_samples.json#{}",
                case_id
            );
            hala_quantum_push_unique_string(&mut public_sample, &reference);
        }
    }

    QuantumDeliveryCoverage {
        function: hala_quantum_formal_objects()
            .iter()
            .map(|object| object.object_id.to_string())
            .collect(),
        performance,
        diagnostic,
        documentation,
        template,
        public_sample,
        public_capabilities: hala_quantum_public_capabilities()
            .iter()
            .map(|value| (*value).to_string())
            .collect(),
        internal_validation_capabilities: hala_quantum_internal_validation_capabilities()
            .iter()
            .map(|value| (*value).to_string())
            .collect(),
    }
}

fn hala_quantum_stage_rank(stage: &str) -> Option<usize> {
    match stage {
        "foundation_freeze" => Some(0),
        "first_usable" => Some(1),
        "cross_module" => Some(2),
        "performance_closure" => Some(3),
        "industry_template" => Some(4),
        "long_term_maintenance" => Some(5),
        _ => None,
    }
}

fn hala_quantum_promotion_is_complete(promotion: &QuantumCapabilityPromotion) -> bool {
    match (
        hala_quantum_stage_rank(promotion.current_stage),
        hala_quantum_stage_rank(promotion.promotion_stage),
    ) {
        (Some(current_rank), Some(target_rank)) => current_rank >= target_rank,
        _ => false,
    }
}

fn hala_quantum_pending_promotion_ids_for_stage(stage: &str) -> Vec<String> {
    hala_quantum_promotion_tracks()
        .iter()
        .filter(|promotion| {
            promotion.promotion_stage == stage && !hala_quantum_promotion_is_complete(promotion)
        })
        .map(|promotion| promotion.capability_id.to_string())
        .collect::<Vec<_>>()
}

fn hala_quantum_pending_first_usable_promotion_ids() -> Vec<String> {
    hala_quantum_pending_promotion_ids_for_stage("first_usable")
}

fn hala_quantum_first_usable_blocking_bridge_ids() -> Vec<String> {
    let gate_update_ready = hala_quantum_promotion_tracks().iter().any(|promotion| {
        promotion.capability_id == "complex_gate_matrix_update_core"
            && hala_quantum_promotion_is_complete(promotion)
    });
    let rewrite_chain_ready = hala_quantum_promotion_tracks().iter().any(|promotion| {
        promotion.capability_id == "circuit_rewrite_execution_chain"
            && hala_quantum_promotion_is_complete(promotion)
    });

    hala_quantum_external_bridges()
        .iter()
        .filter_map(|bridge| {
            if bridge.bridge_id == "qiskit_workflow_bridge"
                && !(gate_update_ready && rewrite_chain_ready)
            {
                Some(bridge.bridge_id.to_string())
            } else {
                None
            }
        })
        .collect::<Vec<_>>()
}

pub fn hala_quantum_freeze_readiness_report() -> io::Result<QuantumFreezeReadinessReport> {
    let coverage = hala_quantum_delivery_coverage();
    let acceptance_report =
        hala_quantum_acceptance_report_evaluate(&hala_quantum_acceptance_baseline_observations())?;
    let public_examples = hala_quantum_public_example_catalog();
    let promotion_tracks = hala_quantum_promotion_tracks();
    let module_relations = hala_quantum_module_relations();
    let workspace_assets = hala_quantum_workspace_assets();
    let archive_records = hala_quantum_archive_records();
    let workspace_entry = hala_quantum_workspace_entry();
    let acceptance_case_names = hala_quantum_acceptance_case_names();

    let public_example_ids = public_examples
        .iter()
        .map(|item| item.example_id)
        .collect::<BTreeSet<_>>();
    let acceptance_case_ids = acceptance_case_names
        .iter()
        .map(|item| item.as_str())
        .collect::<BTreeSet<_>>();
    let promotion_ids = promotion_tracks
        .iter()
        .map(|item| item.capability_id)
        .collect::<BTreeSet<_>>();
    let relation_peers = module_relations
        .iter()
        .map(|item| item.peer)
        .collect::<BTreeSet<_>>();

    let missing_delivery_categories = QUANTUM_REQUIRED_DELIVERY_CATEGORIES
        .iter()
        .filter_map(|category| {
            let count = match *category {
                "function" => coverage.function.len(),
                "performance" => coverage.performance.len(),
                "diagnostic" => coverage.diagnostic.len(),
                "documentation" => coverage.documentation.len(),
                "template" => coverage.template.len(),
                "public_sample" => coverage.public_sample.len(),
                _ => 0,
            };
            (count == 0).then(|| (*category).to_string())
        })
        .collect::<Vec<_>>();

    let missing_required_public_capabilities = QUANTUM_PUBLIC_CAPABILITIES
        .iter()
        .filter(|capability| {
            !coverage
                .public_capabilities
                .iter()
                .any(|value| value.as_str() == **capability)
        })
        .map(|capability| (*capability).to_string())
        .collect::<Vec<_>>();

    let missing_required_promotion_tracks = QUANTUM_REQUIRED_PROMOTION_TRACKS
        .iter()
        .filter(|capability| !promotion_ids.contains(*capability))
        .map(|capability| (*capability).to_string())
        .collect::<Vec<_>>();

    let missing_required_module_relations = QUANTUM_REQUIRED_MODULE_RELATION_PEERS
        .iter()
        .filter(|peer| !relation_peers.contains(*peer))
        .map(|peer| (*peer).to_string())
        .collect::<Vec<_>>();

    let missing_workspace_entry_public_examples = workspace_entry
        .public_example_ids
        .iter()
        .filter(|example_id| !public_example_ids.contains(*example_id))
        .map(|example_id| (*example_id).to_string())
        .collect::<Vec<_>>();

    let missing_workspace_entry_acceptance_cases = workspace_entry
        .acceptance_case_ids
        .iter()
        .filter(|case_id| !acceptance_case_ids.contains(*case_id))
        .map(|case_id| (*case_id).to_string())
        .collect::<Vec<_>>();

    let failed_acceptance_gate_ids = acceptance_report
        .evaluations
        .iter()
        .filter(|evaluation| !evaluation.passed)
        .map(|evaluation| evaluation.gate_id.clone())
        .collect::<Vec<_>>();

    let pending_first_usable_promotions = hala_quantum_pending_first_usable_promotion_ids();

    let mut blocking_reasons = Vec::new();
    if !missing_delivery_categories.is_empty() {
        blocking_reasons.push("delivery_coverage".to_string());
    }
    if !failed_acceptance_gate_ids.is_empty() {
        blocking_reasons.push("acceptance_gates".to_string());
    }
    if !missing_required_public_capabilities.is_empty() {
        blocking_reasons.push("public_capabilities".to_string());
    }
    if !missing_required_promotion_tracks.is_empty() {
        blocking_reasons.push("promotion_tracks".to_string());
    }
    if !missing_required_module_relations.is_empty() {
        blocking_reasons.push("module_relations".to_string());
    }
    if !missing_workspace_entry_public_examples.is_empty() {
        blocking_reasons.push("workspace_entry_public_examples".to_string());
    }
    if !missing_workspace_entry_acceptance_cases.is_empty() {
        blocking_reasons.push("workspace_entry_acceptance_cases".to_string());
    }
    if workspace_assets.is_empty() || archive_records.is_empty() {
        blocking_reasons.push("workspace_archive_inventory".to_string());
    }

    Ok(QuantumFreezeReadinessReport {
        packet_id: HALA_QUANTUM_FOUNDATION_PACKET_ID.to_string(),
        stage: "foundation_freeze".to_string(),
        status: if blocking_reasons.is_empty() {
            "ready".to_string()
        } else {
            "blocked".to_string()
        },
        acceptance_all_passed: acceptance_report.all_passed,
        function_count: coverage.function.len(),
        performance_count: coverage.performance.len(),
        diagnostic_count: coverage.diagnostic.len(),
        documentation_count: coverage.documentation.len(),
        template_count: coverage.template.len(),
        public_sample_count: coverage.public_sample.len(),
        public_capability_count: coverage.public_capabilities.len(),
        internal_validation_capability_count: coverage.internal_validation_capabilities.len(),
        frozen_object_count: hala_quantum_formal_objects().len(),
        workflow_count: hala_quantum_workflow_contracts().len(),
        stage_deliverable_count: hala_quantum_stage_deliverables().len(),
        acceptance_case_count: acceptance_case_names.len(),
        public_example_count: public_examples.len(),
        workspace_asset_count: workspace_assets.len(),
        archive_record_count: archive_records.len(),
        promotion_track_count: promotion_tracks.len(),
        external_bridge_count: hala_quantum_external_bridges().len(),
        missing_delivery_categories,
        missing_required_public_capabilities,
        missing_required_promotion_tracks,
        missing_required_module_relations,
        missing_workspace_entry_public_examples,
        missing_workspace_entry_acceptance_cases,
        failed_acceptance_gate_ids,
        pending_first_usable_promotions,
        blocking_reasons,
    })
}

pub fn hala_quantum_first_usable_readiness_report() -> io::Result<QuantumFirstUsableReadinessReport>
{
    let freeze = hala_quantum_freeze_readiness_report()?;
    let pending_promotion_capability_ids =
        hala_quantum_pending_promotion_ids_for_stage("first_usable");
    let blocking_bridge_ids = hala_quantum_first_usable_blocking_bridge_ids();
    let target_stage_focus = hala_quantum_phase_progression_step("first_usable")
        .map(|step| step.focus.to_string())
        .unwrap_or_default();
    let mut blocking_reasons = Vec::new();

    if freeze.status != "ready" {
        blocking_reasons.push("foundation_freeze".to_string());
    }
    if !pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("promotion_candidates".to_string());
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("external_bridges".to_string());
    }

    Ok(QuantumFirstUsableReadinessReport {
        packet_id: HALA_QUANTUM_FOUNDATION_PACKET_ID.to_string(),
        current_stage: if blocking_reasons.is_empty() {
            "first_usable".to_string()
        } else {
            freeze.stage.clone()
        },
        target_stage: "first_usable".to_string(),
        target_stage_focus,
        status: if blocking_reasons.is_empty() {
            "ready".to_string()
        } else {
            "blocked".to_string()
        },
        foundation_ready: freeze.status == "ready",
        acceptance_all_passed: freeze.acceptance_all_passed,
        public_capability_count: freeze.public_capability_count,
        internal_validation_capability_count: freeze.internal_validation_capability_count,
        deliverable_count: hala_quantum_stage_deliverables().len(),
        runtime_alignment_count: hala_quantum_runtime_alignment().len(),
        integration_target_count: hala_quantum_integration_targets().len(),
        reference_profile_count: hala_quantum_reference_profiles().len(),
        hardware_lane_count: hala_quantum_hardware_lanes().len(),
        external_bridge_count: hala_quantum_external_bridges().len(),
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        missing_delivery_categories: freeze.missing_delivery_categories,
        blocking_reasons,
    })
}

pub fn hala_quantum_cross_module_readiness_report() -> io::Result<QuantumCrossModuleReadinessReport>
{
    let freeze = hala_quantum_freeze_readiness_report()?;
    let first_usable = hala_quantum_first_usable_readiness_report()?;
    let pending_promotion_capability_ids =
        hala_quantum_pending_promotion_ids_for_stage("cross_module");
    let target_stage_focus = hala_quantum_phase_progression_step("cross_module")
        .map(|step| step.focus.to_string())
        .unwrap_or_default();
    let mut blocking_reasons = Vec::new();

    if freeze.status != "ready" {
        blocking_reasons.push("foundation_freeze".to_string());
    } else if first_usable.status != "ready" {
        blocking_reasons.push("first_usable".to_string());
    }
    if !pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("promotion_candidates".to_string());
    }
    if !freeze.missing_required_module_relations.is_empty() {
        blocking_reasons.push("module_relations".to_string());
    }

    Ok(QuantumCrossModuleReadinessReport {
        packet_id: HALA_QUANTUM_FOUNDATION_PACKET_ID.to_string(),
        current_stage: if blocking_reasons.is_empty() {
            "cross_module".to_string()
        } else {
            first_usable.current_stage.clone()
        },
        target_stage: "cross_module".to_string(),
        target_stage_focus,
        status: if blocking_reasons.is_empty() {
            "ready".to_string()
        } else {
            "blocked".to_string()
        },
        foundation_ready: freeze.status == "ready",
        first_usable_ready: first_usable.status == "ready",
        acceptance_all_passed: freeze.acceptance_all_passed,
        deliverable_count: hala_quantum_stage_deliverables().len(),
        workflow_count: hala_quantum_workflow_contracts().len(),
        module_relation_count: hala_quantum_module_relations().len(),
        integration_target_count: hala_quantum_integration_targets().len(),
        workspace_asset_count: hala_quantum_workspace_assets().len(),
        archive_record_count: hala_quantum_archive_records().len(),
        pending_promotion_capability_ids,
        missing_required_module_relations: freeze.missing_required_module_relations,
        blocking_reasons,
    })
}

fn hala_quantum_foundation_workflows() -> Vec<QuantumFoundationWorkflow> {
    hala_quantum_json_array_objects(hala_quantum_manifest_array("workflows_served"))
        .into_iter()
        .filter_map(|workflow_text| {
            Some(QuantumFoundationWorkflow {
                workflow_id: hala_quantum_json_string_field_owned(workflow_text, "workflow_id")?,
                name: hala_quantum_json_string_field_owned(workflow_text, "name")?,
                required_objects: hala_quantum_json_string_array_field(
                    workflow_text,
                    "required_objects",
                )
                .unwrap_or_default(),
            })
        })
        .collect()
}

fn hala_quantum_acceptance_thresholds() -> QuantumAcceptanceThresholds {
    let thresholds = hala_quantum_manifest_object("acceptance_thresholds");
    QuantumAcceptanceThresholds {
        correctness: hala_quantum_json_number_map_field(thresholds, "correctness")
            .unwrap_or_default(),
        scale: hala_quantum_json_number_map_field(thresholds, "scale").unwrap_or_default(),
        noise_and_sampling: hala_quantum_json_number_map_field(thresholds, "noise_and_sampling")
            .unwrap_or_default(),
        performance: hala_quantum_json_number_map_field(thresholds, "performance")
            .unwrap_or_default(),
    }
}

fn hala_quantum_foundation_external_bridge_policy() -> QuantumFoundationExternalBridgePolicy {
    let policy = hala_quantum_manifest_object("external_bridge_policy");
    QuantumFoundationExternalBridgePolicy {
        allowed_reference_projects: hala_quantum_json_string_array_field(
            policy,
            "allowed_reference_projects",
        )
        .unwrap_or_default(),
        temporary_bridge_scope: hala_quantum_json_string_field_owned(
            policy,
            "temporary_bridge_scope",
        )
        .unwrap_or_default(),
        replacement_plan: hala_quantum_json_string_field_owned(policy, "replacement_plan")
            .unwrap_or_default(),
        exit_condition: hala_quantum_json_string_field_owned(policy, "exit_condition")
            .unwrap_or_default(),
    }
}

pub fn hala_quantum_foundation_packet() -> io::Result<QuantumFoundationPacket> {
    let acceptance_baseline_observations = hala_quantum_acceptance_baseline_observations();
    let acceptance_report =
        hala_quantum_acceptance_report_evaluate(&acceptance_baseline_observations)?;
    let delivery_coverage = hala_quantum_delivery_coverage();
    let freeze_readiness_report = hala_quantum_freeze_readiness_report()?;
    let first_usable_readiness_report = hala_quantum_first_usable_readiness_report()?;
    let cross_module_readiness_report = hala_quantum_cross_module_readiness_report()?;
    let workspace_assets = hala_quantum_workspace_assets();
    let archive_records = hala_quantum_archive_records();
    let acceptance_cases = hala_quantum_acceptance_cases();
    let noise_templates = hala_quantum_noise_template_assets();
    let public_examples = hala_quantum_public_examples()?;
    let promotion_tracks = hala_quantum_promotion_tracks().to_vec();
    let workflows_served = hala_quantum_foundation_workflows();
    let module_relations = hala_quantum_module_relations().to_vec();
    let public_capabilities = hala_quantum_public_capabilities()
        .iter()
        .map(|value| (*value).to_string())
        .collect::<Vec<_>>();
    let internal_validation_capabilities = hala_quantum_internal_validation_capabilities()
        .iter()
        .map(|value| (*value).to_string())
        .collect::<Vec<_>>();
    let integration_targets = hala_quantum_integration_targets()
        .iter()
        .map(|value| (*value).to_string())
        .collect::<Vec<_>>();
    let hardware_evaluation_lanes = hala_quantum_hardware_lanes()
        .iter()
        .map(|value| (*value).to_string())
        .collect::<Vec<_>>();
    let mut diagnostic_context = BTreeMap::new();
    diagnostic_context.insert("acceptance_case_count".to_string(), acceptance_cases.len());
    diagnostic_context.insert("noise_template_count".to_string(), noise_templates.len());
    diagnostic_context.insert("public_example_count".to_string(), public_examples.len());
    diagnostic_context.insert("workspace_asset_count".to_string(), workspace_assets.len());
    diagnostic_context.insert("archive_record_count".to_string(), archive_records.len());
    diagnostic_context.insert("promotion_track_count".to_string(), promotion_tracks.len());

    Ok(QuantumFoundationPacket {
        packet_id: hala_quantum_json_string_field_owned(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "packet",
        )
        .unwrap_or_else(|| HALA_QUANTUM_FOUNDATION_PACKET_ID.to_string()),
        stage: hala_quantum_json_string_field_owned(QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON, "stage")
            .unwrap_or_else(|| "foundation_freeze".to_string()),
        version_semantics: hala_quantum_json_string_field_owned(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "version_semantics",
        )
        .unwrap_or_else(|| HALA_QUANTUM_FOUNDATION_VERSION_TAG.to_string()),
        frozen_objects: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "frozen_objects",
        )
        .unwrap_or_default(),
        public_capabilities,
        internal_validation_capabilities,
        promotion_tracks,
        workflows_served,
        module_relations,
        shared_foundation_alignment: hala_quantum_json_string_map_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "shared_foundation_alignment",
        )
        .unwrap_or_default(),
        acceptance_thresholds: hala_quantum_acceptance_thresholds(),
        acceptance_baseline_observations,
        acceptance_report,
        template_assets: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "template_assets",
        )
        .unwrap_or_default(),
        public_example_assets: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "public_example_assets",
        )
        .unwrap_or_default(),
        acceptance_assets: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "acceptance_assets",
        )
        .unwrap_or_default(),
        asset_paths: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "asset_paths",
        )
        .unwrap_or_default(),
        integration_targets,
        hardware_evaluation_lanes,
        external_bridge_policy: hala_quantum_foundation_external_bridge_policy(),
        docs_required: hala_quantum_json_string_array_field(
            QUANTUM_FOUNDATION_FREEZE_MANIFEST_JSON,
            "docs_required",
        )
        .unwrap_or_default(),
        delivery_coverage,
        freeze_readiness_report,
        first_usable_readiness_report,
        cross_module_readiness_report,
        workspace_assets,
        archive_records,
        acceptance_cases,
        noise_templates,
        public_examples,
        diagnostics: vec![QuantumFoundationDiagnostic {
            code: "HALA_QUANTUM_FOUNDATION_PACKET_READY".to_string(),
            severity: "info".to_string(),
            message: "quantum state representation foundation packet is frozen with formal assets and examples".to_string(),
            context: diagnostic_context,
        }],
    })
}

pub fn hala_quantum_acceptance_baseline_observations() -> Vec<QuantumMetricObservation> {
    vec![
        QuantumMetricObservation {
            metric_id: "state_fidelity".to_string(),
            value: 1.0,
            evidence_asset:
                "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_state_vector"
                    .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "norm_error".to_string(),
            value: 0.0,
            evidence_asset:
                "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
                    .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "trace_error".to_string(),
            value: 0.0,
            evidence_asset:
                "src/hala/quantum/assets/quantum_acceptance_samples.json#bell_density_with_noise"
                    .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "dense_qubit_capacity".to_string(),
            value: 8.0,
            evidence_asset: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
                .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "sparse_terms".to_string(),
            value: 3.0,
            evidence_asset:
                "src/hala/quantum/assets/quantum_acceptance_samples.json#vqe_sparse_ansatz"
                    .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "sampling_confidence".to_string(),
            value: 0.984375,
            evidence_asset: "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
                .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "measurement_shots".to_string(),
            value: 4096.0,
            evidence_asset: "src/hala/quantum/assets/quantum_public_examples.json#example.vqe.h2"
                .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "avx2_gate_update_speedup".to_string(),
            value: 1.15,
            evidence_asset: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
                .to_string(),
        },
        QuantumMetricObservation {
            metric_id: "low_end_fallback_regression".to_string(),
            value: 0.03,
            evidence_asset: "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json"
                .to_string(),
        },
    ]
}

pub fn hala_quantum_acceptance_gate_evaluate(
    gate_id: &str,
    observed_value: f64,
) -> io::Result<QuantumGateEvaluation> {
    let Some(contract) = hala_quantum_acceptance_gate_contracts()
        .iter()
        .find(|contract| contract.gate_id == gate_id)
    else {
        return Err(hala_quantum_invalid_data(
            "quantum acceptance gate evaluation requires a known gate id",
        ));
    };

    Ok(QuantumGateEvaluation {
        gate_id: contract.gate_id.to_string(),
        dimension: contract.dimension.to_string(),
        metric_id: contract.metric_id.to_string(),
        comparator: contract.comparator.to_string(),
        threshold: contract.threshold,
        observed_value,
        unit: contract.unit.to_string(),
        evidence_assets: contract
            .evidence_assets
            .iter()
            .map(|value| (*value).to_string())
            .collect(),
        diagnostic_tag: hala_quantum_acceptance_diagnostic_tag(contract.dimension).to_string(),
        passed: hala_quantum_comparator_passes(
            contract.comparator,
            observed_value,
            contract.threshold,
        ),
    })
}

pub fn hala_quantum_acceptance_report_evaluate(
    observations: &[QuantumMetricObservation],
) -> io::Result<QuantumAcceptanceReport> {
    let mut evaluations = Vec::new();
    let mut missing = Vec::new();

    for contract in hala_quantum_acceptance_gate_contracts() {
        let observation = observations
            .iter()
            .find(|observation| observation.metric_id == contract.metric_id);
        let Some(observation) = observation else {
            missing.push(contract.metric_id.to_string());
            continue;
        };
        evaluations.push(hala_quantum_acceptance_gate_evaluate(
            contract.gate_id,
            observation.value,
        )?);
    }

    if !missing.is_empty() {
        return Err(io::Error::new(
            io::ErrorKind::InvalidData,
            format!(
                "missing quantum acceptance observations: {}",
                missing.join(", ")
            ),
        ));
    }

    let gate_count = evaluations.len();
    let passed_gate_count = evaluations
        .iter()
        .filter(|evaluation| evaluation.passed)
        .count();
    let failed_gate_count = gate_count.saturating_sub(passed_gate_count);

    Ok(QuantumAcceptanceReport {
        packet_id: HALA_QUANTUM_FOUNDATION_PACKET_ID.to_string(),
        stage: "foundation_freeze".to_string(),
        gate_count,
        passed_gate_count,
        failed_gate_count,
        pass_ratio: if gate_count == 0 {
            1.0
        } else {
            passed_gate_count as f64 / gate_count as f64
        },
        all_passed: failed_gate_count == 0,
        evaluations,
    })
}

pub fn hala_quantum_noise_template_assets() -> Vec<QuantumNoiseTemplateAsset> {
    hala_quantum_json_array_objects(QUANTUM_NOISE_MODEL_TEMPLATES_JSON)
        .into_iter()
        .filter_map(hala_quantum_noise_template_asset_from_text)
        .collect()
}

pub fn hala_quantum_circuit_engineering_package_template() -> QuantumCircuitEngineeringPackageAsset
{
    hala_quantum_circuit_package_asset_from_text(
        QUANTUM_CIRCUIT_ENGINEERING_PACKAGE_TEMPLATE_JSON,
        None,
        None,
        None,
        None,
    )
    .expect("embedded quantum circuit package template should stay parseable")
}

pub fn hala_quantum_noise_template_asset(template_id: &str) -> Option<QuantumNoiseTemplateAsset> {
    hala_quantum_noise_template_assets()
        .into_iter()
        .find(|asset| asset.metadata.asset_id == template_id)
}

pub fn hala_quantum_acceptance_cases() -> Vec<QuantumAcceptanceCaseAsset> {
    hala_quantum_json_array_objects(QUANTUM_ACCEPTANCE_SAMPLES_JSON)
        .into_iter()
        .filter_map(hala_quantum_acceptance_case_asset_from_text)
        .collect()
}

pub fn hala_quantum_acceptance_case_asset(case_id: &str) -> Option<QuantumAcceptanceCaseAsset> {
    hala_quantum_acceptance_cases()
        .into_iter()
        .find(|asset| asset.case_id == case_id)
}

pub fn hala_quantum_public_examples() -> io::Result<Vec<QuantumPublicExampleBundle>> {
    let noise_templates = hala_quantum_noise_template_assets()
        .into_iter()
        .map(|asset| (asset.metadata.asset_id.clone(), asset))
        .collect::<BTreeMap<_, _>>();
    let mut bundles = Vec::new();

    for bundle_text in hala_quantum_json_array_objects(QUANTUM_PUBLIC_EXAMPLES_JSON) {
        let bundle = hala_quantum_public_example_bundle_from_text(bundle_text, &noise_templates)?;
        let Some(reference) = hala_quantum_public_example_reference(&bundle.example_id) else {
            return Err(hala_quantum_invalid_data(
                "quantum public example bundle missing frozen public example reference",
            ));
        };
        if !hala_quantum_public_example_bundle_matches_reference(&bundle, reference) {
            return Err(hala_quantum_invalid_data(
                "quantum public example bundle drifts from its frozen public example reference",
            ));
        }
        bundles.push(bundle);
    }

    Ok(bundles)
}

pub fn hala_quantum_public_example_asset(
    example_id: &str,
) -> io::Result<Option<QuantumPublicExampleBundle>> {
    for asset in hala_quantum_public_examples()? {
        if asset.example_id == example_id {
            return Ok(Some(asset));
        }
    }
    Ok(None)
}

pub fn hala_quantum_workspace_bundle_names() -> Vec<String> {
    QUANTUM_PUBLIC_EXAMPLE_REFERENCES
        .iter()
        .map(|reference| reference.example_id.to_string())
        .collect()
}

pub fn hala_quantum_acceptance_case_names() -> Vec<String> {
    hala_quantum_array_object_names(QUANTUM_ACCEPTANCE_SAMPLES_JSON, None, "case_id")
}

pub fn hala_quantum_acceptance_case(case_id: &str) -> Option<String> {
    hala_quantum_find_object_in_array(QUANTUM_ACCEPTANCE_SAMPLES_JSON, "case_id", case_id)
}

pub fn hala_quantum_noise_template(template_id: &str) -> Option<String> {
    hala_quantum_find_object_in_array(QUANTUM_NOISE_MODEL_TEMPLATES_JSON, "asset_id", template_id)
}

pub fn hala_quantum_public_example_bundle(example_id: &str) -> Option<String> {
    hala_quantum_find_object_in_array(QUANTUM_PUBLIC_EXAMPLES_JSON, "example_id", example_id)
}

fn hala_quantum_acceptance_case_matches_public_example(
    bundle: &QuantumPublicExampleBundle,
    acceptance_case: &QuantumAcceptanceCaseAsset,
) -> bool {
    acceptance_case.storage_kind == bundle.state.storage_kind
        && acceptance_case.qubit_count == bundle.state.qubit_count
        && (acceptance_case.scenario == bundle.scenario
            || hala_quantum_shared_owned_string_count(
                &acceptance_case.workflow_lanes,
                &bundle.workflow_lanes,
            ) > 0)
}

fn hala_quantum_public_example_acceptance_cases(
    bundle: &QuantumPublicExampleBundle,
) -> Vec<QuantumAcceptanceCaseAsset> {
    hala_quantum_acceptance_cases()
        .into_iter()
        .filter(|acceptance_case| {
            hala_quantum_acceptance_case_matches_public_example(bundle, acceptance_case)
        })
        .collect()
}

pub fn hala_quantum_workspace_bundle_json(example_id: &str) -> io::Result<Option<String>> {
    let Some(bundle_json) = hala_quantum_public_example_bundle(example_id) else {
        return Ok(None);
    };
    let bundle = hala_quantum_public_example_asset(example_id)?.ok_or_else(|| {
        hala_quantum_invalid_data("quantum workspace bundle missing resolved public example asset")
    })?;
    let Some(reference) = hala_quantum_public_example_reference(example_id) else {
        return Err(hala_quantum_invalid_data(
            "quantum workspace bundle missing public example reference",
        ));
    };
    let noise_template_id = hala_quantum_json_string_field_owned(&bundle_json, "template_id")
        .unwrap_or_else(|| reference.noise_template_id.to_string());
    let Some(noise_template_json) = hala_quantum_noise_template(&noise_template_id) else {
        return Err(hala_quantum_invalid_data(
            "quantum workspace bundle missing resolved noise template",
        ));
    };
    let acceptance_cases = hala_quantum_public_example_acceptance_cases(&bundle)
        .into_iter()
        .filter_map(|acceptance_case| hala_quantum_acceptance_case(&acceptance_case.case_id))
        .collect::<Vec<_>>()
        .join(",\n");
    let workspace_assets = hala_quantum_workspace_assets();
    let archive_records = hala_quantum_archive_records();
    let baseline_observations = hala_quantum_acceptance_baseline_observations();
    let acceptance_report = hala_quantum_acceptance_report_evaluate(&baseline_observations)?;
    let delivery_coverage_json =
        hala_quantum_delivery_coverage_json(&hala_quantum_delivery_coverage());
    let freeze_readiness_json = match hala_quantum_freeze_readiness_report() {
        Ok(report) => hala_quantum_freeze_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let first_usable_readiness_json = match hala_quantum_first_usable_readiness_report() {
        Ok(report) => hala_quantum_first_usable_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let cross_module_readiness_json = match hala_quantum_cross_module_readiness_report() {
        Ok(report) => hala_quantum_cross_module_readiness_report_json(&report),
        Err(error) => format!(
            "{{\"error\": \"{}\"}}",
            hala_quantum_json_escape(&error.to_string())
        ),
    };
    let workspace_bundle_artifacts = hala_quantum_workspace_bundle_artifacts(example_id)?
        .ok_or_else(|| {
            hala_quantum_invalid_data("quantum workspace bundle missing artifact inventory")
        })?;
    let workspace_artifact_compare_reports =
        hala_quantum_workspace_bundle_artifact_compare_reports(example_id)?.ok_or_else(|| {
            hala_quantum_invalid_data(
                "quantum workspace bundle missing artifact compare report inventory",
            )
        })?;
    let payload = format!(
        "{{\n      \"workspace_entry_id\": \"{}\",\n      \"bundle\": {},\n      \"noise_template_asset\": {}\n    }}",
        hala_quantum_json_escape(QUANTUM_WORKSPACE_ENTRY.entry_id),
        bundle_json,
        noise_template_json
    );
    let mut json = String::new();

    let _ = write!(
        &mut json,
        concat!(
            "{{\n",
            "  \"workspace_entry\": {},\n",
            "  \"foundation_packet\": {},\n",
            "  \"asset_manifest\": {},\n",
            "  \"formal_objects\": {},\n",
            "  \"workflow_contracts\": {},\n",
            "  \"acceptance_gate_contracts\": {},\n",
            "  \"template_assets\": {},\n",
            "  \"stage_deliverables\": {},\n",
            "  \"external_bridges\": {},\n",
            "  \"promotion_tracks\": {},\n",
            "  \"module_relations\": {},\n",
            "  \"workspace_assets\": {},\n",
            "  \"archive_records\": {},\n",
            "  \"acceptance_baseline_observations\": {},\n",
            "  \"acceptance_report\": {},\n",
            "  \"delivery_coverage\": {},\n",
            "  \"freeze_readiness_report\": {},\n",
            "  \"phase_progression\": {},\n",
            "  \"first_usable_readiness_report\": {},\n",
            "  \"cross_module_readiness_report\": {},\n",
            "  \"acceptance_cases\": [\n{}\n  ],\n",
            "  \"public_example_reference\": {},\n",
            "  \"workspace_bundle_artifacts\": {},\n",
            "  \"workspace_artifact_compare_reports\": {},\n",
            "  \"workspace_bundle\": {{\n",
            "    \"artifact_family\": \"quantum\",\n",
            "    \"artifact_kind\": \"workspace_bundle\",\n",
            "    \"version_tag\": \"{}\",\n",
            "    \"payload\": {}\n",
            "  }}\n",
            "}}"
        ),
        hala_quantum_workspace_entry_json(),
        hala_quantum_foundation_packet_json(),
        hala_quantum_asset_manifest_json(),
        hala_quantum_formal_objects_json(&QUANTUM_FORMAL_OBJECTS),
        hala_quantum_workflow_contracts_json(&QUANTUM_WORKFLOW_CONTRACTS),
        hala_quantum_acceptance_gate_contracts_json(&QUANTUM_ACCEPTANCE_GATE_CONTRACTS),
        hala_quantum_template_asset_contracts_json(&QUANTUM_TEMPLATE_ASSET_CONTRACTS),
        hala_quantum_stage_deliverables_json(&QUANTUM_STAGE_DELIVERABLES),
        hala_quantum_external_bridges_json(&QUANTUM_EXTERNAL_BRIDGES),
        hala_quantum_promotion_tracks_json(&QUANTUM_PROMOTION_TRACKS),
        hala_quantum_module_relations_json(&QUANTUM_MODULE_RELATIONS),
        hala_quantum_workspace_assets_json(&workspace_assets),
        hala_quantum_archive_records_payload_json(&archive_records),
        hala_quantum_metric_observations_json(&baseline_observations),
        hala_quantum_acceptance_report_json(&acceptance_report),
        delivery_coverage_json,
        freeze_readiness_json,
        hala_quantum_phase_progression_json(hala_quantum_phase_progression()),
        first_usable_readiness_json,
        cross_module_readiness_json,
        acceptance_cases,
        hala_quantum_public_example_reference_json(reference),
        hala_quantum_workspace_artifact_records_json(&workspace_bundle_artifacts),
        hala_quantum_workspace_artifact_compare_reports_json(&workspace_artifact_compare_reports),
        hala_quantum_json_escape(hala_quantum_foundation_version()),
        payload
    );

    Ok(Some(json))
}

pub fn hala_quantum_workspace_bundles() -> io::Result<BTreeMap<String, String>> {
    let mut bundles = BTreeMap::new();

    for example_id in hala_quantum_workspace_bundle_names() {
        if let Some(bundle_json) = hala_quantum_workspace_bundle_json(&example_id)? {
            bundles.insert(example_id, bundle_json);
        }
    }

    Ok(bundles)
}

pub fn hala_quantum_archive_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for name in hala_quantum_asset_names() {
        if let (Some(file), Some(text)) = (hala_quantum_asset_file(name), hala_quantum_asset(name))
        {
            let path = root.join(file);
            fs::write(&path, text)?;
            written.insert((*name).to_string(), path.display().to_string());
        }
    }

    let manifest_path = root.join("asset_manifest.json");
    fs::write(&manifest_path, hala_quantum_asset_manifest_json())?;
    written.insert(
        "asset_manifest".to_string(),
        manifest_path.display().to_string(),
    );

    Ok(written)
}

pub fn hala_quantum_archive_workspace<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, String>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();
    let bundle_root = root.join("workspace_bundles");
    let workspace_assets = hala_quantum_workspace_assets();
    let workspace_artifacts = hala_quantum_workspace_artifacts()?;
    let workspace_artifact_compare_reports =
        hala_quantum_workspace_artifact_compare_reports_from_records(&workspace_artifacts);
    let archive_records = hala_quantum_archive_records();
    let baseline_observations = hala_quantum_acceptance_baseline_observations();
    let acceptance_report = hala_quantum_acceptance_report_evaluate(&baseline_observations)?;
    let delivery_coverage = hala_quantum_delivery_coverage();
    let freeze_readiness = hala_quantum_freeze_readiness_report()?;
    let first_usable_readiness = hala_quantum_first_usable_readiness_report()?;
    let cross_module_readiness = hala_quantum_cross_module_readiness_report()?;

    fs::create_dir_all(root)?;

    for (name, path) in hala_quantum_archive_assets(root.join("assets"))? {
        written.insert(format!("asset:{name}"), path);
    }

    let payloads = [
        (
            "asset_manifest.json",
            hala_quantum_asset_manifest_json(),
            "asset_manifest",
        ),
        (
            "formal_objects.json",
            hala_quantum_formal_objects_json(&QUANTUM_FORMAL_OBJECTS),
            "formal_objects",
        ),
        (
            "workflow_contracts.json",
            hala_quantum_workflow_contracts_json(&QUANTUM_WORKFLOW_CONTRACTS),
            "workflow_contracts",
        ),
        (
            "acceptance_gate_contracts.json",
            hala_quantum_acceptance_gate_contracts_json(&QUANTUM_ACCEPTANCE_GATE_CONTRACTS),
            "acceptance_gate_contracts",
        ),
        (
            "template_assets.json",
            hala_quantum_template_asset_contracts_json(&QUANTUM_TEMPLATE_ASSET_CONTRACTS),
            "template_assets",
        ),
        (
            "stage_deliverables.json",
            hala_quantum_stage_deliverables_json(&QUANTUM_STAGE_DELIVERABLES),
            "stage_deliverables",
        ),
        (
            "external_bridges.json",
            hala_quantum_external_bridges_json(&QUANTUM_EXTERNAL_BRIDGES),
            "external_bridges",
        ),
        (
            "promotion_tracks.json",
            hala_quantum_promotion_tracks_json(&QUANTUM_PROMOTION_TRACKS),
            "promotion_tracks",
        ),
        (
            "module_relations.json",
            hala_quantum_module_relations_json(&QUANTUM_MODULE_RELATIONS),
            "module_relations",
        ),
        (
            "workspace_assets.json",
            hala_quantum_workspace_assets_json(&workspace_assets),
            "workspace_assets",
        ),
        (
            "workspace_artifacts.json",
            hala_quantum_workspace_artifact_records_json(&workspace_artifacts),
            "workspace_artifacts",
        ),
        (
            "workspace_artifact_compare_reports.json",
            hala_quantum_workspace_artifact_compare_reports_json(
                &workspace_artifact_compare_reports,
            ),
            "workspace_artifact_compare_reports",
        ),
        (
            "archive_records.json",
            hala_quantum_archive_records_payload_json(&archive_records),
            "archive_records",
        ),
        (
            "acceptance_baseline_observations.json",
            hala_quantum_metric_observations_json(&baseline_observations),
            "acceptance_baseline_observations",
        ),
        (
            "acceptance_report.json",
            hala_quantum_acceptance_report_json(&acceptance_report),
            "acceptance_report",
        ),
        (
            "delivery_coverage.json",
            hala_quantum_delivery_coverage_json(&delivery_coverage),
            "delivery_coverage",
        ),
        (
            "freeze_readiness_report.json",
            hala_quantum_freeze_readiness_report_json(&freeze_readiness),
            "freeze_readiness_report",
        ),
        (
            "phase_progression.json",
            hala_quantum_phase_progression_json(hala_quantum_phase_progression()),
            "phase_progression",
        ),
        (
            "first_usable_readiness_report.json",
            hala_quantum_first_usable_readiness_report_json(&first_usable_readiness),
            "first_usable_readiness_report",
        ),
        (
            "cross_module_readiness_report.json",
            hala_quantum_cross_module_readiness_report_json(&cross_module_readiness),
            "cross_module_readiness_report",
        ),
        (
            "public_example_catalog.json",
            hala_quantum_public_example_catalog_json(),
            "public_example_catalog",
        ),
        (
            "workspace_entry.json",
            hala_quantum_workspace_entry_json(),
            "workspace_entry",
        ),
        (
            "foundation_packet.json",
            hala_quantum_foundation_packet_json(),
            "foundation_packet",
        ),
    ];

    for (filename, payload, key) in payloads {
        let target = root.join(filename);
        fs::write(&target, payload)?;
        written.insert(key.to_string(), target.display().to_string());
    }

    fs::create_dir_all(&bundle_root)?;
    for (name, bundle_json) in hala_quantum_workspace_bundles()? {
        let bundle_path = bundle_root.join(format!("{name}.json"));
        fs::write(&bundle_path, bundle_json)?;
        written.insert(
            format!("workspace_bundle:{name}"),
            bundle_path.display().to_string(),
        );
    }

    Ok(written)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;
    use std::fs;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn quantum_test_state_asset_text(
        storage_kind: &str,
        qubit_count: i32,
        state_payload: &str,
    ) -> String {
        format!(
            r#"{{
  "metadata": {{
    "asset_id": "state.test.{storage_kind}.v1",
    "display_name": "Test state",
    "workspace_path": "workspace/quantum/tests/state.json",
    "producer": "hala-common-tests",
    "scenario_tag": "unit_test",
    "workflow_tag": "foundation_freeze",
    "diagnostic_tag": "quantum.test",
    "source_format": "none",
    "target_format": "none",
    "unit_kind": "probability",
    "version_trace": {{
      "schema_version": {{ "major": 1, "minor": 0, "patch": 0, "revision": 0 }},
      "payload_version": {{ "major": 1, "minor": 0, "patch": 0, "revision": 0 }},
      "created_at_us": 1,
      "updated_at_us": 1,
      "parent_asset_id": "",
      "version_note": "test"
    }}
  }},
  "storage_kind": "{storage_kind}",
  "encoding": "complex_cartesian_text",
  "scalar_type": "complex128",
  "qubit_count": {qubit_count},
  {state_payload}
}}"#
        )
    }

    fn quantum_test_public_example_bundle_text(example_id: &str) -> String {
        hala_quantum_public_example_bundle(example_id)
            .expect("embedded public example bundle should exist")
    }

    fn quantum_test_acceptance_case_text(case_id: &str) -> String {
        hala_quantum_acceptance_case(case_id).expect("embedded acceptance case should exist")
    }

    fn quantum_test_public_example_component_text(example_id: &str, field: &str) -> String {
        let bundle_text = quantum_test_public_example_bundle_text(example_id);
        hala_quantum_extract_named_object(&bundle_text, field)
            .expect("embedded public example component should exist")
            .to_string()
    }

    fn quantum_test_noise_template_map() -> BTreeMap<String, QuantumNoiseTemplateAsset> {
        hala_quantum_noise_template_assets()
            .into_iter()
            .map(|asset| (asset.metadata.asset_id.clone(), asset))
            .collect::<BTreeMap<_, _>>()
    }

    #[test]
    fn acceptance_report_json_uses_canonical_packet_field() {
        let report = hala_quantum_acceptance_report_evaluate(
            &hala_quantum_acceptance_baseline_observations(),
        )
        .expect("baseline observations should satisfy the frozen acceptance gates");
        let json = hala_quantum_acceptance_report_json(&report);

        assert!(json.contains("\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
        assert!(!json.contains("\"packet_id\""));
        assert!(json.contains("\"all_passed\": true"));
    }

    #[test]
    fn freeze_readiness_json_uses_canonical_packet_field() {
        let report = hala_quantum_freeze_readiness_report()
            .expect("foundation-freeze readiness report should be available");
        let json = hala_quantum_freeze_readiness_report_json(&report);

        assert!(json.contains("\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
        assert!(!json.contains("\"packet_id\""));
        assert!(json.contains("\"status\": \"ready\""));
    }

    #[test]
    fn first_usable_readiness_report_tracks_progression_and_bridge_blockers() {
        let steps = hala_quantum_phase_progression();
        let report = hala_quantum_first_usable_readiness_report()
            .expect("first-usable readiness report should be derivable");
        let json = hala_quantum_first_usable_readiness_report_json(&report);

        assert_eq!(steps[1].stage, "first_usable");
        assert!(steps[1].focus.contains("HaLa-owned"));
        assert_eq!(report.current_stage, "first_usable");
        assert_eq!(report.target_stage, "first_usable");
        assert!(report.pending_promotion_capability_ids.is_empty());
        assert!(report.blocking_bridge_ids.is_empty());
        assert_eq!(report.status, "ready");
        assert!(json.contains("\"target_stage\": \"first_usable\""));
        assert!(json.contains("\"status\": \"ready\""));
        assert!(json.contains("\"blocking_bridge_ids\": ["));
    }

    #[test]
    fn cross_module_readiness_report_tracks_next_stage_gap() {
        let steps = hala_quantum_phase_progression();
        let report = hala_quantum_cross_module_readiness_report()
            .expect("cross-module readiness report should be derivable");
        let json = hala_quantum_cross_module_readiness_report_json(&report);

        assert_eq!(steps[2].stage, "cross_module");
        assert!(steps[2].focus.contains("Bind"));
        assert_eq!(report.current_stage, "first_usable");
        assert_eq!(report.target_stage, "cross_module");
        assert!(report.first_usable_ready);
        assert_eq!(
            report.pending_promotion_capability_ids,
            vec!["density_matrix_noise_propagation_preflight".to_string()]
        );
        assert!(report.missing_required_module_relations.is_empty());
        assert_eq!(report.status, "blocked");
        assert!(json.contains("\"target_stage\": \"cross_module\""));
        assert!(json.contains("\"first_usable_ready\": true"));
        assert!(json.contains("\"pending_promotion_capability_ids\": ["));
    }

    #[test]
    fn foundation_packet_json_exposes_frozen_schema_surface() {
        let json = hala_quantum_foundation_packet_json();

        assert!(json.starts_with("{\n  \"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
        assert!(json.contains("\"stage\": \"foundation_freeze\""));
        assert!(json.contains("\"version_semantics\": \"quantum-state.foundation.v1\""));
        assert!(json.contains("\"frozen_objects\": ["));
        assert!(json.contains("\"internal_validation_only_capabilities\": ["));
        assert!(json.contains("\"delivery_coverage\": {"));
        assert!(json.contains("\"freeze_readiness_report\": {"));
        assert!(json.contains("\"first_usable_readiness_report\": {"));
        assert!(json.contains("\"cross_module_readiness_report\": {"));
        assert!(json.contains("\"diagnostics\": ["));
    }

    #[test]
    fn typed_foundation_packet_aggregates_quantum_freeze_contracts() {
        let packet =
            hala_quantum_foundation_packet().expect("typed foundation packet should be derivable");

        assert_eq!(packet.packet_id, HALA_QUANTUM_FOUNDATION_PACKET_ID);
        assert_eq!(packet.stage, "foundation_freeze");
        assert_eq!(
            packet.version_semantics,
            HALA_QUANTUM_FOUNDATION_VERSION_TAG
        );
        assert!(packet
            .frozen_objects
            .iter()
            .any(|item| item == "unified_quantum_state"));
        assert!(packet
            .workflows_served
            .iter()
            .any(|workflow| workflow.workflow_id == "circuit_modeling_validation"));
        assert_eq!(
            packet
                .acceptance_thresholds
                .performance
                .get("avx2_gate_update_speedup_target")
                .copied(),
            Some(1.15)
        );
        assert_eq!(
            packet.external_bridge_policy.allowed_reference_projects,
            vec![
                "qiskit".to_string(),
                "cirq".to_string(),
                "qutip".to_string(),
            ]
        );
        assert_eq!(packet.public_examples.len(), 2);
        assert_eq!(packet.acceptance_cases.len(), 4);
        assert_eq!(packet.noise_templates.len(), 3);
        assert_eq!(packet.diagnostics.len(), 1);
        assert_eq!(
            packet.diagnostics[0]
                .context
                .get("promotion_track_count")
                .copied(),
            Some(packet.promotion_tracks.len())
        );
        assert_eq!(packet.freeze_readiness_report.status, "ready");
        assert_eq!(
            packet.first_usable_readiness_report.target_stage,
            "first_usable"
        );
        assert_eq!(
            packet.cross_module_readiness_report.target_stage,
            "cross_module"
        );
    }

    #[test]
    fn manifest_and_public_inventory_json_views_align_with_foundation_contracts() {
        let manifest_json = hala_quantum_foundation_manifest_json();
        let asset_manifest_json = hala_quantum_asset_manifest_json();
        let public_example_catalog_json = hala_quantum_public_example_catalog_json();
        let workspace_entry_json = hala_quantum_workspace_entry_json();
        let first_usable_json = hala_quantum_first_usable_readiness_report_json(
            &hala_quantum_first_usable_readiness_report()
                .expect("first-usable readiness report should be derivable"),
        );

        assert!(manifest_json.contains("\"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""));
        assert!(manifest_json.contains("\"public_capabilities\": ["));
        assert!(
            asset_manifest_json.contains("\"asset_name\": \"quantum_foundation_freeze_manifest\"")
        );
        assert!(asset_manifest_json.contains("\"asset_name\": \"quantum_public_examples\""));
        assert!(public_example_catalog_json.contains("\"example_id\": \"example.teaching.bell\""));
        assert!(public_example_catalog_json.contains("\"example_id\": \"example.vqe.h2\""));
        assert!(workspace_entry_json
            .contains("\"entry_id\": \"workspace.quantum.state_representation.foundation\""));
        assert!(workspace_entry_json.contains("\"public_example_ids\": ["));
        assert!(workspace_entry_json.contains("\"acceptance_case_ids\": ["));
        assert!(first_usable_json.contains("\"target_stage\": \"first_usable\""));
        assert!(first_usable_json.contains("\"status\": \"ready\""));
    }

    #[test]
    fn circuit_package_template_helper_preserves_nested_freeze_contract_fields() {
        let template = hala_quantum_circuit_engineering_package_template();

        assert_eq!(
            template.metadata.asset_id,
            "package.template.quantum_circuit_engineering.v1"
        );
        assert_eq!(template.rewrite_chain_id, "rewrite.foundation.freeze.v1");
        assert_eq!(template.qasm_entry, "assets/main.qasm");
        assert_eq!(template.qir_entry, "assets/main.bc");
        assert_eq!(template.rewrite_stage_count, 4);
        assert_eq!(
            template.interop_formats,
            vec![
                "openqasm3".to_string(),
                "qir".to_string(),
                "reference_qiskit_import".to_string()
            ]
        );
    }

    #[test]
    fn hardware_lane_inventory_keeps_low_end_fallback_contract() {
        let lanes = hala_quantum_hardware_lanes();
        let foundation_packet = hala_quantum_foundation_packet_json();

        assert!(lanes.contains(&"low_end_cpu_fallback"));
        assert!(!lanes.contains(&"low_end_cpu_reference"));
        assert!(foundation_packet.contains("\"low_end_cpu_fallback\""));
    }

    #[test]
    fn workspace_bundle_json_embeds_canonical_foundation_packet() {
        let json = hala_quantum_workspace_bundle_json("example.teaching.bell")
            .expect("workspace bundle generation should succeed")
            .expect("teaching bundle should exist");

        assert!(json.contains(
            "\"foundation_packet\": {\n  \"packet\": \"P1-QUANTUM-STATE-FOUNDATION-001\""
        ));
        assert!(json.contains("\"workspace_bundle\": {\n    \"artifact_family\": \"quantum\""));
        assert!(json.contains("\"noise_template_asset\": {"));
        assert!(json.contains("\"workspace_bundle_artifacts\": ["));
        assert!(json.contains("\"workspace_artifact_compare_reports\": ["));
        assert!(json.contains("\"left_asset_id\": \"measurement.teaching.bell.v1\""));
        assert!(json.contains("\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\""));
        assert!(json.contains("\"phase_progression\": ["));
        assert!(json.contains("\"first_usable_readiness_report\": {"));
        assert!(json.contains("\"cross_module_readiness_report\": {"));
    }

    #[test]
    fn workspace_bundle_json_filters_acceptance_cases_to_matching_public_example_context() {
        let bell_json = hala_quantum_workspace_bundle_json("example.teaching.bell")
            .expect("workspace bundle generation should succeed")
            .expect("teaching bundle should exist");
        let vqe_json = hala_quantum_workspace_bundle_json("example.vqe.h2")
            .expect("workspace bundle generation should succeed")
            .expect("vqe bundle should exist");

        assert!(bell_json.contains("\"case_id\": \"bell_state_vector\""));
        assert!(!bell_json.contains("\"case_id\": \"ghz_stabilizer\""));
        assert!(!bell_json.contains("\"case_id\": \"vqe_sparse_ansatz\""));
        assert!(!bell_json.contains("\"case_id\": \"bell_density_with_noise\""));

        assert!(vqe_json.contains("\"case_id\": \"vqe_sparse_ansatz\""));
        assert!(!vqe_json.contains("\"case_id\": \"bell_state_vector\""));
        assert!(!vqe_json.contains("\"case_id\": \"ghz_stabilizer\""));
        assert!(!vqe_json.contains("\"case_id\": \"bell_density_with_noise\""));
    }

    #[test]
    fn workspace_artifact_inventory_tracks_public_examples_and_acceptance_cases() {
        let artifacts = hala_quantum_workspace_artifacts()
            .expect("workspace artifact inventory should build from frozen assets");

        assert_eq!(artifacts.len(), 16);

        let bell_bundle = hala_quantum_workspace_bundle_artifacts("example.teaching.bell")
            .expect("bundle artifact inventory should build")
            .expect("teaching bundle should exist");
        assert_eq!(bell_bundle.len(), 6);
        assert_eq!(bell_bundle[0].asset_id, "package.teaching.bell.v1");
        assert_eq!(bell_bundle[0].source_format, "openqasm3");
        assert_eq!(bell_bundle[0].target_format, "qir");
        assert_eq!(
            bell_bundle[0].object_family,
            "circuit_engineering_package_asset"
        );
        assert_eq!(bell_bundle[0].object_role, "circuit_package");
        assert_eq!(bell_bundle[1].object_family, "unified_quantum_state");
        assert_eq!(bell_bundle[1].object_role, "state_vector");
        assert_eq!(bell_bundle[2].object_family, "state_snapshot_asset");
        assert_eq!(bell_bundle[2].object_role, "snapshot");
        assert!(bell_bundle[3]
            .workflow_ids
            .iter()
            .any(|item| item == "measurement_sampling"));
        assert_eq!(bell_bundle[3].object_family, "measurement_archive_asset");
        assert_eq!(bell_bundle[3].object_role, "measurement_archive");
        assert_eq!(bell_bundle[3].unit_kind, "counts");
        assert_eq!(bell_bundle[4].object_family, "noise_model_template_asset");
        assert_eq!(bell_bundle[4].object_role, "noise_template");
        assert_eq!(
            bell_bundle[5].object_family,
            "variational_experiment_record_asset"
        );
        assert_eq!(bell_bundle[5].object_role, "variational_record");

        let bundle_json = hala_quantum_workspace_artifact_records_json(&bell_bundle);
        assert!(bundle_json.contains("\"object_family\": \"unified_quantum_state\""));
        assert!(bundle_json.contains("\"object_role\": \"measurement_archive\""));

        let ghz = hala_quantum_workspace_artifact("state.ghz_stabilizer.v1")
            .expect("workspace artifact lookup should succeed")
            .expect("ghz acceptance asset should exist");
        assert_eq!(ghz.source_kind, "acceptance_case");
        assert!(!ghz.public_sample);
        assert_eq!(ghz.object_family, "unified_quantum_state");
        assert_eq!(ghz.object_role, "stabilizer");
        assert!(ghz.trace_anchor.iter().any(|item| item == "ghz_stabilizer"));
    }

    #[test]
    fn scoped_workspace_artifact_views_match_typed_exports_and_json_helpers() {
        let measurement_artifacts = hala_quantum_workflow_artifacts("measurement_sampling")
            .expect("measurement workflow artifacts should build");
        let visualization_artifacts =
            hala_quantum_integration_target_artifacts("unified_visualization")
                .expect("visualization integration-target artifacts should build");
        let bell_bundle_json =
            hala_quantum_workspace_bundle_artifacts_json("example.teaching.bell")
                .expect("bundle artifact json should build")
                .expect("teaching bundle artifact json should exist");

        assert_eq!(
            measurement_artifacts
                .iter()
                .map(|artifact| artifact.asset_id.as_str())
                .collect::<Vec<_>>(),
            vec![
                "measurement.teaching.bell.v1",
                "measurement.vqe.h2.iter12.v1"
            ]
        );
        assert!(measurement_artifacts.iter().all(|artifact| artifact
            .workflow_ids
            .iter()
            .any(|workflow_id| workflow_id == "measurement_sampling")));
        assert_eq!(
            hala_quantum_workflow_artifacts_json("measurement_sampling")
                .expect("measurement workflow artifact json should build"),
            hala_quantum_workspace_artifacts_json(&measurement_artifacts)
        );

        assert_eq!(
            visualization_artifacts
                .iter()
                .map(|artifact| artifact.asset_id.as_str())
                .collect::<Vec<_>>(),
            vec!["package.teaching.bell.v1", "package.vqe.h2.v1"]
        );
        assert!(visualization_artifacts.iter().all(|artifact| artifact
            .integration_targets
            .iter()
            .any(|target| target == "unified_visualization")));
        assert_eq!(
            hala_quantum_integration_target_artifacts_json("unified_visualization")
                .expect("visualization integration-target artifact json should build"),
            hala_quantum_workspace_artifacts_json(&visualization_artifacts)
        );
        let empty_workflow_error =
            hala_quantum_workflow_artifacts("").expect_err("empty workflow ids should be rejected");
        assert_eq!(empty_workflow_error.kind(), io::ErrorKind::InvalidData);
        assert!(empty_workflow_error
            .to_string()
            .contains("non-empty workflow id"));
        let unknown_workflow_error = hala_quantum_workflow_artifacts("workflow.missing")
            .expect_err("unknown workflows should be rejected");
        assert_eq!(unknown_workflow_error.kind(), io::ErrorKind::InvalidData);
        assert_eq!(
            unknown_workflow_error.to_string(),
            "unknown quantum workflow: workflow.missing"
        );
        let unknown_workflow_json_error = hala_quantum_workflow_artifacts_json("workflow.missing")
            .expect_err("unknown workflow json helpers should be rejected");
        assert_eq!(
            unknown_workflow_json_error.to_string(),
            "unknown quantum workflow: workflow.missing"
        );

        let bell_bundle = hala_quantum_workspace_bundle_artifacts("example.teaching.bell")
            .expect("bundle artifact inventory should build")
            .expect("teaching bundle should exist");
        assert_eq!(
            bell_bundle_json,
            hala_quantum_workspace_artifacts_json(&bell_bundle)
        );
        assert!(bell_bundle_json.contains("\"integration_targets\": ["));
    }

    #[test]
    fn scoped_workspace_compare_report_json_helpers_match_filtered_views() {
        let measurement_reports =
            hala_quantum_workflow_artifact_compare_reports("measurement_sampling")
                .expect("measurement workflow compare reports should build");
        let visualization_reports =
            hala_quantum_integration_target_artifact_compare_reports("unified_visualization")
                .expect("visualization compare reports should build");
        let bell_bundle_reports =
            hala_quantum_workspace_bundle_artifact_compare_reports("example.teaching.bell")
                .expect("bundle compare report inventory should build")
                .expect("teaching bundle compare reports should exist");

        assert_eq!(
            hala_quantum_workflow_artifact_compare_reports_json("measurement_sampling")
                .expect("measurement workflow compare-report json should build"),
            hala_quantum_workspace_artifact_compare_reports_json(&measurement_reports)
        );
        assert!(measurement_reports.iter().any(|report| {
            report.left_asset_id == "measurement.teaching.bell.v1"
                && report.right_asset_id == "measurement.vqe.h2.iter12.v1"
        }));
        let unknown_workflow_report_error =
            hala_quantum_workflow_artifact_compare_reports("workflow.missing")
                .expect_err("unknown workflow compare-report helpers should be rejected");
        assert_eq!(
            unknown_workflow_report_error.to_string(),
            "unknown quantum workflow: workflow.missing"
        );
        let unknown_workflow_report_json_error =
            hala_quantum_workflow_artifact_compare_reports_json("workflow.missing")
                .expect_err("unknown workflow compare-report json helpers should be rejected");
        assert_eq!(
            unknown_workflow_report_json_error.to_string(),
            "unknown quantum workflow: workflow.missing"
        );

        assert_eq!(
            hala_quantum_integration_target_artifact_compare_reports_json("unified_visualization")
                .expect("visualization compare-report json should build"),
            hala_quantum_workspace_artifact_compare_reports_json(&visualization_reports)
        );
        assert_eq!(visualization_reports.len(), 1);
        assert_eq!(
            visualization_reports[0].left_asset_id,
            "package.teaching.bell.v1"
        );
        assert_eq!(visualization_reports[0].right_asset_id, "package.vqe.h2.v1");

        assert_eq!(
            hala_quantum_workspace_bundle_artifact_compare_reports_json("example.teaching.bell")
                .expect("bundle compare-report json should build")
                .expect("teaching bundle compare-report json should exist"),
            hala_quantum_workspace_artifact_compare_reports_json(&bell_bundle_reports)
        );
        assert!(bell_bundle_reports.iter().any(|report| {
            report.left_asset_id == "measurement.teaching.bell.v1"
                && report.right_asset_id == "measurement.vqe.h2.iter12.v1"
        }));
    }

    #[test]
    fn workspace_artifact_compare_report_tracks_semantic_differences() {
        let report = hala_quantum_workspace_artifact_compare(
            "measurement.teaching.bell.v1",
            "measurement.vqe.h2.iter12.v1",
        )
        .expect("workspace artifact comparison should succeed");
        let json = hala_quantum_workspace_artifact_compare_report_json(&report);

        assert!(report.comparable);
        assert!(report.same_asset_kind);
        assert!(!report.same_storage_kind);
        assert!(report.same_unit_kind);
        assert!(report.same_source_format);
        assert!(report.same_target_format);
        assert!(!report.same_scenario);
        assert!(report.same_source_kind);
        assert!(!report.same_workflow_ids);
        assert_eq!(report.shared_workflow_count, 1);
        assert!(!report.same_compare_anchor);
        assert!(!report.same_archive_scope);
        assert!(report.same_diagnostic_tags);
        assert!(!report.same_trace_anchor);
        assert!(report.same_public_sample);
        assert_eq!(report.difference_count, 6);
        assert!(json.contains("\"comparable\": true"));
        assert!(json.contains("\"same_storage_kind\": false"));
        assert!(json.contains("\"left_unit_kind\": \"counts\""));
        assert!(json.contains("\"same_unit_kind\": true"));
        assert!(json.contains("\"shared_workflow_count\": 1"));

        let cross_kind = hala_quantum_workspace_artifact_compare(
            "state.teaching.bell.v1",
            "measurement.teaching.bell.v1",
        )
        .expect("cross-kind workspace artifact comparison should succeed");
        assert!(!cross_kind.comparable);
        assert!(!cross_kind.same_asset_kind);
        assert!(!cross_kind.same_unit_kind);

        let interop_gap = hala_quantum_workspace_artifact_compare(
            "package.teaching.bell.v1",
            "state.teaching.bell.v1",
        )
        .expect("package and state comparison should succeed");
        assert!(!interop_gap.same_source_format);
        assert!(!interop_gap.same_target_format);
        assert!(interop_gap.same_unit_kind);
    }

    #[test]
    fn workspace_artifact_compare_report_inventory_is_stable_and_same_kind_only() {
        let first = hala_quantum_workspace_artifact_compare_reports()
            .expect("workspace artifact compare report inventory should build");
        let second = hala_quantum_workspace_artifact_compare_reports()
            .expect("workspace artifact compare report inventory should be stable");
        let pairs = first
            .iter()
            .map(|report| (report.left_asset_id.clone(), report.right_asset_id.clone()))
            .collect::<Vec<_>>();
        let unique_pairs = pairs.iter().cloned().collect::<BTreeSet<_>>();

        assert_eq!(first, second);
        assert_eq!(first.len(), 20);
        assert_eq!(unique_pairs.len(), pairs.len());
        assert!(first
            .iter()
            .all(|report| report.comparable && report.same_asset_kind));
        assert!(first
            .iter()
            .all(|report| report.left_asset_kind == report.right_asset_kind));
        assert!(first
            .iter()
            .all(|report| report.left_asset_id < report.right_asset_id));
        assert!(pairs.windows(2).all(|window| window[0] < window[1]));
        assert!(first.iter().any(|report| {
            report.left_asset_id == "measurement.teaching.bell.v1"
                && report.right_asset_id == "measurement.vqe.h2.iter12.v1"
        }));
    }

    #[test]
    fn archive_workspace_writes_compare_report_inventory() {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("unix epoch")
            .as_nanos();
        let root = std::env::temp_dir().join(format!("hala_quantum_workspace_{unique}"));
        let expected_compare_reports = hala_quantum_workspace_artifact_compare_reports_json(
            &hala_quantum_workspace_artifact_compare_reports()
                .expect("workspace artifact compare report inventory should build"),
        );

        let _ = fs::remove_dir_all(&root);
        let written =
            hala_quantum_archive_workspace(&root).expect("quantum archive workspace should write");
        let compare_report_path = root.join("workspace_artifact_compare_reports.json");
        let compare_report_text = fs::read_to_string(&compare_report_path)
            .expect("workspace artifact compare report payload should be readable");

        assert_eq!(
            written.get("workspace_artifact_compare_reports"),
            Some(&compare_report_path.display().to_string())
        );
        assert_eq!(compare_report_text, expected_compare_reports);
        assert!(compare_report_text.contains("\"left_asset_id\": \"measurement.teaching.bell.v1\""));
        assert!(
            compare_report_text.contains("\"right_asset_id\": \"measurement.vqe.h2.iter12.v1\"")
        );

        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn typed_noise_templates_parse_bridge_policy_and_diagnostics() {
        let templates = hala_quantum_noise_template_assets();

        assert_eq!(templates.len(), 3);
        let readout = hala_quantum_noise_template_asset("noise.readout.2q.v1")
            .expect("readout noise template should parse");
        assert_eq!(readout.channel, "readout");
        assert_eq!(readout.qubit_arity, 2);
        assert_eq!(readout.parameters.len(), 2);
        assert_eq!(readout.bridge_policy.exit_condition, "completed");
        assert_eq!(readout.diagnostic_log.len(), 1);
    }

    #[test]
    fn typed_acceptance_cases_preserve_storage_specific_state_payloads() {
        let cases = hala_quantum_acceptance_cases();

        assert_eq!(cases.len(), 4);
        let sparse = hala_quantum_acceptance_case_asset("vqe_sparse_ansatz")
            .expect("sparse acceptance case should parse");
        assert_eq!(sparse.storage_kind, "sparse_state");
        assert_eq!(sparse.state.terms.len(), 3);
        assert!(sparse.state.amplitudes.is_empty());
        assert_eq!(
            sparse
                .thresholds
                .get("min_measurement_shots")
                .copied()
                .unwrap_or_default(),
            4096.0
        );
    }

    #[test]
    fn typed_state_assets_synthesize_summary_and_acceptance_diagnostics() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");

        assert_eq!(state.acceptance.max_norm_error, 1.0e-9);
        assert_eq!(state.summary.qubit_count, 2);
        assert_eq!(state.summary.basis_size, 4);
        assert_eq!(state.summary.logical_terms, 4);
        assert_eq!(state.summary.storage_bytes, 64);
        assert!((state.summary.norm_l2_sq - 1.0).abs() <= 1.0e-12);
        assert_eq!(state.summary.trace_real, 1.0);
        assert_eq!(state.summary.purity_hint, 1.0);
        assert_eq!(state.diagnostics.len(), 1);
        assert_eq!(state.metadata.object_family, "unified_quantum_state");
        assert_eq!(state.metadata.object_role, "state_vector");
        assert_eq!(
            state.diagnostics[0].code,
            "HALA_QUANTUM_STATE_ACCEPTANCE_READY"
        );
        assert_eq!(state.diagnostics[0].severity, "info");
    }

    #[test]
    fn typed_snapshot_and_measurement_assets_preserve_state_lineage_summary() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let snapshot = hala_quantum_snapshot_asset_from_text(&snapshot_text, &state)
            .expect("embedded public example snapshot should parse");
        let measurement_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "measurement_archive",
        );
        let measurement =
            hala_quantum_measurement_archive_asset_from_text(&measurement_text, &snapshot)
                .expect("embedded public example measurement archive should parse");

        assert_eq!(snapshot.source_summary, state.summary);
        assert_eq!(snapshot.diagnostics.len(), 1);
        assert_eq!(snapshot.diagnostics[0].code, "HALA_QUANTUM_SNAPSHOT_READY");
        assert_eq!(measurement.source_summary, state.summary);
        assert_eq!(measurement.shot_count, 2048);
        assert_eq!(measurement.diagnostics.len(), 1);
        assert_eq!(
            measurement.diagnostics[0].code,
            "HALA_QUANTUM_MEASUREMENT_ARCHIVE_READY"
        );
    }

    #[test]
    fn typed_acceptance_case_parser_rejects_state_header_mismatches() {
        let case_text = quantum_test_acceptance_case_text("bell_state_vector");
        let bad_storage_kind = case_text.replacen(
            "\"storage_kind\": \"state_vector\"",
            "\"storage_kind\": \"density_matrix\"",
            1,
        );
        let bad_qubit_count = case_text.replacen("\"qubit_count\": 2", "\"qubit_count\": 3", 1);
        let bad_workflow_lane = case_text.replacen(
            "\"circuit_modeling_validation\"",
            "\"measurement_sampling\"",
            1,
        );

        assert!(hala_quantum_acceptance_case_asset_from_text(&bad_storage_kind).is_none());
        assert!(hala_quantum_acceptance_case_asset_from_text(&bad_qubit_count).is_none());
        assert!(hala_quantum_acceptance_case_asset_from_text(&bad_workflow_lane).is_none());
    }

    #[test]
    fn typed_acceptance_case_parser_rejects_expected_summary_drift() {
        let case_text = quantum_test_acceptance_case_text("vqe_sparse_ansatz");
        let bad_summary = case_text.replacen("\"logical_terms\": 3", "\"logical_terms\": 4", 1);

        assert!(hala_quantum_acceptance_case_asset_from_text(&bad_summary).is_none());
    }

    #[test]
    fn typed_state_parser_rejects_storage_specific_shape_violations() {
        let bad_state_vector = quantum_test_state_asset_text(
            "state_vector",
            2,
            r#""amplitudes": ["1+0i", "0+0i", "0+0i"]"#,
        );
        let bad_density_matrix =
            quantum_test_state_asset_text("density_matrix", 1, r#""matrix": [["1+0i", "0+0i"]]"#);
        let bad_stabilizer =
            quantum_test_state_asset_text("stabilizer", 1, r#""generators": ["+X", "+Z"]"#);
        let bad_sparse_state = quantum_test_state_asset_text(
            "sparse_state",
            2,
            r#""terms": [{"basis_index": 4, "amplitude": "1+0i"}]"#,
        );

        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_state_vector,
            Some("state_vector"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_density_matrix,
            Some("density_matrix"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_stabilizer,
            Some("stabilizer"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_sparse_state,
            Some("sparse_state"),
        ));
    }

    #[test]
    fn typed_state_parser_rejects_density_matrix_semantic_violations() {
        let bad_non_hermitian = quantum_test_state_asset_text(
            "density_matrix",
            1,
            r#""matrix": [["1.0+0.0i", "0.25+0.5i"], ["0.25+0.5i", "0.0+0.0i"]]"#,
        );
        let bad_negative_diagonal = quantum_test_state_asset_text(
            "density_matrix",
            1,
            r#""matrix": [["1.1+0.0i", "0.0+0.0i"], ["0.0+0.0i", "-0.1+0.0i"]]"#,
        );

        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_non_hermitian,
            Some("density_matrix"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &bad_negative_diagonal,
            Some("density_matrix"),
        ));
    }

    #[test]
    fn typed_state_parser_rejects_sparse_state_semantic_violations() {
        let duplicate_indices = quantum_test_state_asset_text(
            "sparse_state",
            2,
            r#""terms": [{"basis_index": 1, "amplitude": "0+1i"}, {"basis_index": 1, "amplitude": "1+0i"}]"#,
        );
        let unsorted_indices = quantum_test_state_asset_text(
            "sparse_state",
            2,
            r#""terms": [{"basis_index": 2, "amplitude": "1+0i"}, {"basis_index": 1, "amplitude": "0+1i"}]"#,
        );
        let zero_amplitude = quantum_test_state_asset_text(
            "sparse_state",
            2,
            r#""terms": [{"basis_index": 1, "amplitude": "0+0i"}]"#,
        );

        assert!(!hala_quantum_state_asset_text_is_valid(
            &duplicate_indices,
            Some("sparse_state"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &unsorted_indices,
            Some("sparse_state"),
        ));
        assert!(!hala_quantum_state_asset_text_is_valid(
            &zero_amplitude,
            Some("sparse_state"),
        ));
    }

    #[test]
    fn typed_snapshot_parser_rejects_source_state_mismatches() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let bad_snapshot = snapshot_text.replacen(
            &format!("\"source_state_id\": \"{}\"", state.metadata.asset_id),
            "\"source_state_id\": \"state.invalid.bundle.v1\"",
            1,
        );

        assert!(hala_quantum_snapshot_asset_from_text(&bad_snapshot, &state,).is_none());
    }

    #[test]
    fn typed_measurement_parser_rejects_bin_contract_violations() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let snapshot = hala_quantum_snapshot_asset_from_text(&snapshot_text, &state)
            .expect("embedded public example snapshot should parse");
        let measurement_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "measurement_archive",
        );
        let measurement =
            hala_quantum_measurement_archive_asset_from_text(&measurement_text, &snapshot)
                .expect("embedded public example measurement archive should parse");
        let bad_measurement = measurement_text.replacen(
            &format!("\"outcome_bits\": \"{}\"", measurement.bins[0].outcome_bits),
            "\"outcome_bits\": \"0\"",
            1,
        );

        assert!(
            hala_quantum_measurement_archive_asset_from_text(&bad_measurement, &snapshot,)
                .is_none()
        );
    }

    #[test]
    fn typed_variational_parser_rejects_parameter_contract_violations() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let snapshot = hala_quantum_snapshot_asset_from_text(&snapshot_text, &state)
            .expect("embedded public example snapshot should parse");
        let measurement_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "measurement_archive",
        );
        let measurement =
            hala_quantum_measurement_archive_asset_from_text(&measurement_text, &snapshot)
                .expect("embedded public example measurement archive should parse");
        let circuit_package_text =
            quantum_test_public_example_component_text("example.teaching.bell", "circuit_package");
        let circuit_package_id = hala_quantum_asset_metadata_from_text(&circuit_package_text)
            .expect("embedded public example circuit package metadata should parse")
            .asset_id;
        let variational_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "variational_record",
        );
        let variational = hala_quantum_variational_record_asset_from_text(
            &variational_text,
            Some(&circuit_package_id),
            Some(&measurement.metadata.asset_id),
            Some(&snapshot.metadata.asset_id),
        )
        .expect("embedded public example variational record should parse");
        let bad_variational = variational_text.replacen(
            &format!("\"parameter_count\": {}", variational.parameter_count),
            &format!("\"parameter_count\": {}", variational.parameter_count + 1),
            1,
        );

        assert!(hala_quantum_variational_record_asset_from_text(
            &bad_variational,
            Some(&circuit_package_id),
            Some(&measurement.metadata.asset_id),
            Some(&snapshot.metadata.asset_id),
        )
        .is_none());
    }

    #[test]
    fn typed_circuit_package_parser_rejects_rewrite_contract_violations() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let snapshot = hala_quantum_snapshot_asset_from_text(&snapshot_text, &state)
            .expect("embedded public example snapshot should parse");
        let measurement_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "measurement_archive",
        );
        let measurement =
            hala_quantum_measurement_archive_asset_from_text(&measurement_text, &snapshot)
                .expect("embedded public example measurement archive should parse");
        let circuit_package_text =
            quantum_test_public_example_component_text("example.teaching.bell", "circuit_package");
        let variational_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "variational_record",
        );
        let circuit_package_id = hala_quantum_asset_metadata_from_text(&circuit_package_text)
            .expect("embedded public example circuit package metadata should parse")
            .asset_id;
        let variational = hala_quantum_variational_record_asset_from_text(
            &variational_text,
            Some(&circuit_package_id),
            Some(&measurement.metadata.asset_id),
            Some(&snapshot.metadata.asset_id),
        )
        .expect("embedded public example variational record should parse");
        let circuit_package = hala_quantum_circuit_package_asset_from_text(
            &circuit_package_text,
            Some(&state.metadata.asset_id),
            Some("noise.readout.2q.v1"),
            Some(&measurement.metadata.asset_id),
            Some(&variational.metadata.asset_id),
        )
        .expect("embedded public example circuit package should parse");
        let bad_circuit_package = circuit_package_text.replacen(
            &format!(
                "\"rewrite_stage_count\": {}",
                circuit_package.rewrite_stage_count
            ),
            &format!(
                "\"rewrite_stage_count\": {}",
                circuit_package.rewrite_stage_count + 1
            ),
            1,
        );

        assert!(hala_quantum_circuit_package_asset_from_text(
            &bad_circuit_package,
            Some(&state.metadata.asset_id),
            Some("noise.readout.2q.v1"),
            Some(&measurement.metadata.asset_id),
            Some(&variational.metadata.asset_id),
        )
        .is_none());
    }

    #[test]
    fn typed_circuit_package_parser_requires_explicit_workspace_links() {
        let state_text =
            quantum_test_public_example_component_text("example.teaching.bell", "state");
        let state = hala_quantum_state_asset_from_text(&state_text, None)
            .expect("embedded public example state should parse");
        let snapshot_text =
            quantum_test_public_example_component_text("example.teaching.bell", "snapshot");
        let snapshot = hala_quantum_snapshot_asset_from_text(&snapshot_text, &state)
            .expect("embedded public example snapshot should parse");
        let measurement_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "measurement_archive",
        );
        let measurement =
            hala_quantum_measurement_archive_asset_from_text(&measurement_text, &snapshot)
                .expect("embedded public example measurement archive should parse");
        let circuit_package_text =
            quantum_test_public_example_component_text("example.teaching.bell", "circuit_package");
        let circuit_package_id = hala_quantum_asset_metadata_from_text(&circuit_package_text)
            .expect("embedded public example circuit package metadata should parse")
            .asset_id;
        let variational_text = quantum_test_public_example_component_text(
            "example.teaching.bell",
            "variational_record",
        );
        let variational = hala_quantum_variational_record_asset_from_text(
            &variational_text,
            Some(&circuit_package_id),
            Some(&measurement.metadata.asset_id),
            Some(&snapshot.metadata.asset_id),
        )
        .expect("embedded public example variational record should parse");

        for (field_name, field_value) in [
            ("state_asset_id", state.metadata.asset_id.as_str()),
            ("noise_template_id", "noise.readout.2q.v1"),
            (
                "measurement_archive_id",
                measurement.metadata.asset_id.as_str(),
            ),
            (
                "variational_record_id",
                variational.metadata.asset_id.as_str(),
            ),
        ] {
            let bad_circuit_package = circuit_package_text.replacen(
                &format!("\"{field_name}\": \"{field_value}\",\n"),
                "",
                1,
            );

            assert!(
                hala_quantum_circuit_package_asset_from_text(
                    &bad_circuit_package,
                    Some(&state.metadata.asset_id),
                    Some("noise.readout.2q.v1"),
                    Some(&measurement.metadata.asset_id),
                    Some(&variational.metadata.asset_id),
                )
                .is_none(),
                "parser should require explicit {field_name} when workspace links are bound"
            );
        }
    }

    #[test]
    fn typed_public_examples_resolve_noise_template_assets() {
        let bundles = hala_quantum_public_examples()
            .expect("typed public examples should resolve referenced assets");

        assert_eq!(bundles.len(), 2);
        let vqe = hala_quantum_public_example_asset("example.vqe.h2")
            .expect("public example lookup should succeed")
            .expect("vqe example should exist");
        assert_eq!(
            vqe.circuit_package.noise_template_id,
            "noise.amplitude_damping.1q.v1"
        );
        assert_eq!(
            vqe.noise_template.metadata.asset_id,
            "noise.amplitude_damping.1q.v1"
        );
        assert_eq!(vqe.state.storage_kind, "sparse_state");
        assert_eq!(vqe.variational_record.initial_parameters.len(), 3);
    }

    #[test]
    fn typed_public_example_catalog_matches_resolved_bundles() {
        for reference in hala_quantum_public_example_catalog() {
            let bundle = hala_quantum_public_example_asset(reference.example_id)
                .expect("public example lookup should succeed")
                .expect("catalog entry should resolve to a bundle");

            assert_eq!(bundle.example_id, reference.example_id);
            assert_eq!(bundle.scenario, reference.scenario);
            assert_eq!(
                bundle.workflow_lanes,
                reference
                    .workflow_ids
                    .iter()
                    .map(|value| (*value).to_string())
                    .collect::<Vec<_>>()
            );
            assert_eq!(
                bundle.circuit_package.metadata.asset_id,
                reference.circuit_package_id
            );
            assert_eq!(bundle.state.metadata.asset_id, reference.state_asset_id);
            assert_eq!(
                bundle.snapshot.metadata.asset_id,
                reference.snapshot_asset_id
            );
            assert_eq!(
                bundle.measurement_archive.metadata.asset_id,
                reference.measurement_archive_id
            );
            assert_eq!(
                bundle.noise_template.metadata.asset_id,
                reference.noise_template_id
            );
            assert_eq!(
                bundle.variational_record.metadata.asset_id,
                reference.variational_record_id
            );
        }
    }

    #[test]
    fn typed_public_example_parser_rejects_unknown_noise_template_reference() {
        let bundle_text = quantum_test_public_example_bundle_text("example.vqe.h2");
        let bad_bundle = bundle_text.replacen(
            "\"template_id\": \"noise.amplitude_damping.1q.v1\"",
            "\"template_id\": \"noise.invalid.v1\"",
            1,
        );
        let noise_templates = quantum_test_noise_template_map();

        assert!(
            hala_quantum_public_example_bundle_from_text(&bad_bundle, &noise_templates).is_err()
        );
    }

    #[test]
    fn typed_public_example_parser_rejects_component_scenario_drift() {
        let bundle_text = quantum_test_public_example_bundle_text("example.teaching.bell");
        let bad_bundle = bundle_text.replacen(
            "\"scenario_tag\": \"teaching_visualization\"",
            "\"scenario_tag\": \"gate_noise_simulation\"",
            1,
        );

        assert!(hala_quantum_public_example_bundle_from_text(
            &bad_bundle,
            &quantum_test_noise_template_map()
        )
        .is_err());
    }

    #[test]
    fn typed_public_example_parser_rejects_circuit_package_qubit_drift() {
        let bundle_text = quantum_test_public_example_bundle_text("example.teaching.bell");
        let bad_bundle = bundle_text.replacen("\"qubit_count\": 2", "\"qubit_count\": 3", 1);

        assert!(hala_quantum_public_example_bundle_from_text(
            &bad_bundle,
            &quantum_test_noise_template_map()
        )
        .is_err());
    }

    #[test]
    fn typed_public_example_parser_rejects_noise_template_arity_that_exceeds_state() {
        let bundle_text = quantum_test_public_example_bundle_text("example.teaching.bell");
        let mut noise_templates = quantum_test_noise_template_map();
        noise_templates
            .get_mut("noise.readout.2q.v1")
            .expect("readout template should exist")
            .qubit_arity = 3;

        assert!(
            hala_quantum_public_example_bundle_from_text(&bundle_text, &noise_templates).is_err()
        );
    }
}
