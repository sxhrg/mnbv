//! HaLa Graph — Graph algorithms and data structures

use std::cmp::Reverse;
use std::collections::hash_map::DefaultHasher;
use std::collections::{BTreeMap, BTreeSet, BinaryHeap, HashMap, HashSet, VecDeque};
use std::fs;
use std::hash::{Hash, Hasher};
use std::path::Path;

use serde::{Deserialize, Serialize};
use serde_json::{Map, Value};
use thiserror::Error;

pub const HALA_GRAPH_FOUNDATION_JSON: &str = include_str!("../assets/graph_foundation_freeze.json");
pub const HALA_GRAPH_ACCEPTANCE_MANIFEST_JSON: &str =
    include_str!("../assets/graph_acceptance_manifest.json");
pub const HALA_GRAPH_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../assets/graph_template_bundle.json");
pub const HALA_GRAPH_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../assets/graph_public_samples.json");
pub const HALA_GRAPH_TABLE_CONTRACTS_JSON: &str =
    include_str!("../assets/graph_table_contracts.json");
pub const HALA_GRAPH_HARDWARE_PLANS_JSON: &str =
    include_str!("../assets/graph_hardware_plans.json");
pub const HALA_GRAPH_KNOWLEDGE_TEMPLATE_JSON: &str =
    include_str!("../assets/knowledge_graph_template.json");
pub const HALA_GRAPH_TRANSPORT_REPLAY_TEMPLATE_JSON: &str =
    include_str!("../assets/transport_replay_template.json");
pub const HALA_GRAPH_COMMUNITY_TEMPLATE_JSON: &str =
    include_str!("../assets/community_report_template.json");
pub const HALA_GRAPH_KNOWLEDGE_WAREHOUSE_JSON: &str =
    include_str!("../assets/knowledge_graph_warehouse.json");
pub const HALA_GRAPH_TRANSPORT_WAREHOUSE_JSON: &str =
    include_str!("../assets/transport_graph_warehouse.json");
pub const HALA_GRAPH_TRANSPORT_REPLAY_JSON: &str =
    include_str!("../assets/transport_dynamic_replay.json");
pub const HALA_GRAPH_TRANSPORT_REPLAYED_WAREHOUSE_JSON: &str =
    include_str!("../assets/transport_replayed_graph_warehouse.json");
pub const HALA_GRAPH_TRANSPORT_PATH_TASK_JSON: &str =
    include_str!("../assets/transport_path_task.json");
pub const HALA_GRAPH_TRANSPORT_FLOW_BENCHMARK_JSON: &str =
    include_str!("../assets/transport_flow_benchmark.json");
pub const HALA_GRAPH_COMMUNITY_WAREHOUSE_JSON: &str =
    include_str!("../assets/community_network_warehouse.json");
pub const HALA_GRAPH_COMMUNITY_REPORT_JSON: &str = include_str!("../assets/community_report.json");

pub const HALA_GRAPH_FROZEN_ASSET_NAMES: [&str; 17] = [
    "foundation_packet",
    "acceptance_manifest",
    "template_bundle",
    "public_samples",
    "table_contracts",
    "hardware_plans",
    "knowledge_graph_template",
    "transport_replay_template",
    "community_report_template",
    "knowledge_graph_warehouse",
    "transport_graph_warehouse",
    "transport_dynamic_replay",
    "transport_replayed_graph_warehouse",
    "transport_path_task",
    "transport_flow_benchmark",
    "community_network_warehouse",
    "community_report",
];

pub const HALA_GRAPH_FROZEN_ASSET_PATHS: [&str; 17] = [
    "rsrc/hala-graph/assets/graph_foundation_freeze.json",
    "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
    "rsrc/hala-graph/assets/graph_template_bundle.json",
    "rsrc/hala-graph/assets/graph_public_samples.json",
    "rsrc/hala-graph/assets/graph_table_contracts.json",
    "rsrc/hala-graph/assets/graph_hardware_plans.json",
    "rsrc/hala-graph/assets/knowledge_graph_template.json",
    "rsrc/hala-graph/assets/transport_replay_template.json",
    "rsrc/hala-graph/assets/community_report_template.json",
    "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
    "rsrc/hala-graph/assets/transport_graph_warehouse.json",
    "rsrc/hala-graph/assets/transport_dynamic_replay.json",
    "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json",
    "rsrc/hala-graph/assets/transport_path_task.json",
    "rsrc/hala-graph/assets/transport_flow_benchmark.json",
    "rsrc/hala-graph/assets/community_network_warehouse.json",
    "rsrc/hala-graph/assets/community_report.json",
];

pub const HALA_GRAPH_FOUNDATION_PACKET_ID: &str = "P1-GRAPH-FOUNDATION-001";
pub const HALA_GRAPH_FOUNDATION_STAGE: &str = "base_freeze";
pub const HALA_GRAPH_FOUNDATION_VERSION: &str = "graph.foundation.v1";

pub const HALA_GRAPH_PUBLIC_CAPABILITIES: [&str; 8] = [
    "graph_object_warehouse",
    "warehouse_compare_and_archive",
    "dynamic_replay_set",
    "path_analysis_task_sheet",
    "max_flow_min_cut_benchmark_hook",
    "community_discovery_report",
    "csr_csc_compression",
    "graphml_gexf_interop",
];

pub const HALA_GRAPH_INTERNAL_VALIDATION_CAPABILITIES: [&str; 5] = [
    "neo4j_gds_acceptance_reference",
    "graphblas_template_reference",
    "avx2_traversal_lane_eval",
    "avx512_sparse_batch_lane_eval",
    "gpu_rank_lane_eval",
];

pub const HALA_GRAPH_PENDING_FIRST_USABLE_PROMOTION_IDS: [&str; 2] =
    ["csr_csc_compression", "path_analysis_task_sheet"];

const HALA_GRAPH_WAREHOUSE_OBJECT_KIND: &str = "graph_object_warehouse";
pub const HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND: &str = "dynamic_replay_set";
const HALA_GRAPH_PATH_TASK_OBJECT_KIND: &str = "path_analysis_task_sheet";
const HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND: &str = "flow_benchmark_hook";
const HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND: &str = "community_discovery_report";
const HALA_GRAPH_FOUNDATION_PACKET_WORKSPACE_KIND: &str = "graph_foundation_packet";
const HALA_GRAPH_ACCEPTANCE_MANIFEST_ID: &str = "graph_acceptance_manifest_v1";
const HALA_GRAPH_TEMPLATE_BUNDLE_ID: &str = "graph_template_bundle_v1";
const HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID: &str = "graph_public_samples_v1";
const HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID: &str = "graph_table_contracts_v1";
const HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID: &str = "graph_hardware_plans_v1";
const HALA_GRAPH_FROZEN_FOUNDATION_PACKET_NAMES: [&str; 1] = ["foundation_packet"];
const HALA_GRAPH_FROZEN_ACCEPTANCE_MANIFEST_NAMES: [&str; 1] = ["acceptance_manifest"];
const HALA_GRAPH_FROZEN_TEMPLATE_BUNDLE_NAMES: [&str; 1] = ["template_bundle"];
const HALA_GRAPH_FROZEN_PUBLIC_SAMPLE_BUNDLE_NAMES: [&str; 1] = ["public_samples"];
const HALA_GRAPH_FROZEN_TABLE_CONTRACT_BUNDLE_NAMES: [&str; 1] = ["table_contracts"];
const HALA_GRAPH_FROZEN_WAREHOUSE_NAMES: [&str; 4] = [
    "knowledge_graph_warehouse",
    "transport_graph_warehouse",
    "transport_replayed_graph_warehouse",
    "community_network_warehouse",
];
const HALA_GRAPH_FROZEN_DYNAMIC_REPLAY_NAMES: [&str; 1] = ["transport_dynamic_replay"];
const HALA_GRAPH_FROZEN_PATH_TASK_NAMES: [&str; 1] = ["transport_path_task"];
const HALA_GRAPH_FROZEN_FLOW_BENCHMARK_NAMES: [&str; 1] = ["transport_flow_benchmark"];
const HALA_GRAPH_FROZEN_COMMUNITY_REPORT_NAMES: [&str; 1] = ["community_report"];
const HALA_GRAPH_FROZEN_HARDWARE_PLAN_BUNDLE_NAMES: [&str; 1] = ["hardware_plans"];
const HALA_GRAPH_REQUIRED_DELIVERY_CATEGORIES: [&str; 8] = [
    "documentation",
    "template",
    "public_sample",
    "performance",
    "format",
    "hardware",
    "functional",
    "diagnostic",
];
const HALA_GRAPH_FIRST_USABLE_TARGET_STAGE: &str = "first_usable_capability";
const HALA_GRAPH_FIRST_USABLE_TARGET_FOCUS: &str =
    "Promote self-developed graph storage, replay, path, and benchmark capabilities only after the frozen foundation stays green.";

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
pub struct GraphFoundationReadinessReport {
    pub packet_id: &'static str,
    pub current_stage: &'static str,
    pub version_tag: &'static str,
    pub foundation_packet_ready: bool,
    pub acceptance_manifest_ready: bool,
    pub template_bundle_ready: bool,
    pub public_sample_bundle_ready: bool,
    pub table_contract_bundle_ready: bool,
    pub hardware_plan_bundle_ready: bool,
    pub public_capabilities_ready: bool,
    pub internal_validation_capabilities_ready: bool,
    pub first_usable_promotion_ready: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub pending_first_usable_promotion_count: usize,
    pub archive_asset_count: usize,
    pub passed: bool,
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize)]
pub struct GraphFirstUsableReadinessReport {
    pub packet_id: String,
    pub current_stage: String,
    pub target_stage: String,
    pub target_stage_focus: String,
    pub status: String,
    pub ready: bool,
    pub foundation_ready: bool,
    pub acceptance_all_passed: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub integration_target_count: usize,
    pub hardware_lane_count: usize,
    pub pending_promotion_ids: Vec<String>,
    pub blocking_bridge_ids: Vec<String>,
    pub missing_delivery_categories: Vec<String>,
    pub blocking_reasons: Vec<String>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct GraphFirstUsablePromotionGate {
    pub capability_id: String,
    pub current_state: String,
    pub target_state: String,
    pub target_stage: String,
    pub status: String,
    pub ready: bool,
    pub metrics: BTreeMap<String, f64>,
    pub condition: String,
    pub summary: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphObjectMetadata {
    pub schema_version: usize,
    pub revision: usize,
    pub lineage_revision: usize,
    pub object_kind: String,
    pub source_format: String,
    pub directed: bool,
    pub dynamic_graph: bool,
    pub multi_attribute: bool,
    pub object_id: String,
    pub project_id: String,
    pub workspace_id: String,
    pub object_name: String,
    pub stage: String,
    pub scenario: String,
    pub created_at: String,
    pub updated_at: String,
    pub producer: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphFieldDescriptor {
    pub name: String,
    pub kind: String,
    pub unit: String,
    pub encoding: String,
    pub precision: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphWarehouseNode {
    pub node_id: usize,
    pub active: bool,
    pub attributes: Map<String, Value>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphWarehouseEdge {
    pub src: usize,
    pub dst: usize,
    pub weight: f64,
    pub active: bool,
    pub time_begin: i64,
    pub time_end: i64,
    pub attributes: Map<String, Value>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphDiagnosticRecord {
    pub code: String,
    pub severity: String,
    pub message: String,
    pub context: Map<String, Value>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphVersionTraceStep {
    pub step_index: usize,
    pub stage: String,
    pub input_object_id: String,
    pub output_object_id: String,
    pub note: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphReplayEvent {
    pub event_id: String,
    pub kind: String,
    pub timestamp_us: i64,
    pub node: Option<usize>,
    pub src: Option<usize>,
    pub dst: Option<usize>,
    pub weight: Option<f64>,
    pub field_name: Option<String>,
    pub value: Option<Value>,
    pub attributes: Map<String, Value>,
    pub note: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphWarehouseAsset {
    pub version_tag: String,
    pub metadata: GraphObjectMetadata,
    pub workspace_object_kind: String,
    pub formal_asset_path: String,
    pub compare_group: String,
    pub integration_targets: Vec<String>,
    pub acceptance_case_ids: Vec<String>,
    pub exportable_formats: Vec<String>,
    pub node_fields: Vec<GraphFieldDescriptor>,
    pub edge_fields: Vec<GraphFieldDescriptor>,
    pub nodes: Vec<GraphWarehouseNode>,
    pub edges: Vec<GraphWarehouseEdge>,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub version_trace: Vec<GraphVersionTraceStep>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphDynamicReplayAsset {
    pub version_tag: String,
    pub metadata: GraphObjectMetadata,
    pub formal_asset_path: String,
    pub base_object_id: String,
    pub result_metadata: GraphObjectMetadata,
    pub result_compare_group: String,
    pub result_acceptance_case_ids: Vec<String>,
    pub workflow_lanes: Vec<String>,
    pub events: Vec<GraphReplayEvent>,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub version_trace: Vec<GraphVersionTraceStep>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphPathAnalysisTaskAsset {
    pub version_tag: String,
    pub metadata: GraphObjectMetadata,
    pub source_object_id: String,
    pub formal_asset_path: String,
    pub workflow_lanes: Vec<String>,
    pub algorithm: String,
    pub source_nodes: Vec<usize>,
    pub target_node: usize,
    pub distance_by_node: HashMap<usize, f64>,
    pub parent_by_node: HashMap<usize, Option<usize>>,
    pub push_count: usize,
    pub pop_count: usize,
    pub relax_count: usize,
    pub benchmark_group: String,
    pub execution_chain: Vec<String>,
    pub status: String,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub version_trace: Vec<GraphVersionTraceStep>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphFlowBenchmarkAsset {
    pub version_tag: String,
    pub metadata: GraphObjectMetadata,
    pub source_object_id: String,
    pub formal_asset_path: String,
    pub workflow_lanes: Vec<String>,
    pub algorithm: String,
    pub source_node: usize,
    pub sink_node: usize,
    pub max_flow_value: f64,
    pub min_cut_value: f64,
    pub source_partition_nodes: Vec<usize>,
    pub sink_partition_nodes: Vec<usize>,
    pub push_count: usize,
    pub pop_count: usize,
    pub relax_count: usize,
    pub augment_count: usize,
    pub benchmark_group: String,
    pub execution_chain: Vec<String>,
    pub status: String,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub version_trace: Vec<GraphVersionTraceStep>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphCommunityDiscoveryReportAsset {
    pub version_tag: String,
    pub metadata: GraphObjectMetadata,
    pub source_object_id: String,
    pub formal_asset_path: String,
    pub workflow_lanes: Vec<String>,
    pub algorithm: String,
    pub membership_by_node: HashMap<usize, usize>,
    pub community_count: usize,
    pub scc_count: usize,
    pub bridge_edges: Vec<[usize; 2]>,
    pub modularity: f64,
    pub iteration_count: usize,
    pub status: String,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub version_trace: Vec<GraphVersionTraceStep>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphAcceptanceCaseAsset {
    pub case_id: String,
    pub stage: String,
    pub scenario: String,
    pub asset_path: String,
    pub required_objects: Vec<String>,
    pub workflow_lanes: Vec<String>,
    pub thresholds: HashMap<String, f64>,
    pub evidence: Vec<String>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphAcceptanceManifestAsset {
    pub version_tag: String,
    pub stage: String,
    pub manifest_id: String,
    pub deliverable_id: String,
    pub dimensions: Vec<String>,
    pub thresholds: HashMap<String, f64>,
    pub cases: Vec<GraphAcceptanceCaseAsset>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct GraphTemplateAsset {
    pub template_id: String,
    pub display_name: String,
    pub scenario: String,
    pub workflow_lane: String,
    pub asset_path: String,
    pub primary_object_id: String,
    pub required_objects: Vec<String>,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphTemplateBundleAsset {
    pub version_tag: String,
    pub stage: String,
    pub bundle_id: String,
    pub deliverable_id: String,
    pub integration_targets: Vec<String>,
    pub templates: Vec<GraphTemplateAsset>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphPublicSamplePackageAsset {
    pub sample_id: String,
    pub display_name: String,
    pub asset_path: String,
    pub scenario: String,
    pub workflow_lanes: Vec<String>,
    pub object_ids: Vec<String>,
    pub package_kinds: Vec<String>,
    pub integration_targets: Vec<String>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphAssetIndexEntry {
    pub object_id: String,
    pub artifact_kind: String,
    pub asset_path: String,
    pub scenario: String,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphPublicSampleBundleAsset {
    pub version_tag: String,
    pub stage: String,
    pub bundle_id: String,
    pub deliverable_id: String,
    pub integration_targets: Vec<String>,
    pub samples: Vec<GraphPublicSamplePackageAsset>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphTableContractAsset {
    pub contract_id: String,
    pub display_name: String,
    pub scenario: String,
    pub table_role: String,
    pub storage_format: String,
    pub schema_version: usize,
    pub metadata_version: usize,
    pub object_ids: Vec<String>,
    pub key_columns: Vec<String>,
    pub required_consumers: Vec<String>,
    pub fields: Vec<GraphFieldDescriptor>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphTableContractBundleAsset {
    pub version_tag: String,
    pub stage: String,
    pub bundle_id: String,
    pub contracts: Vec<GraphTableContractAsset>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphHardwarePlanAsset {
    pub lane_id: String,
    pub display_name: String,
    pub target_capability: String,
    pub target_stage: String,
    pub scheduler_lane: String,
    pub acceleration_path: String,
    pub stable_fallback: String,
    pub promotion_gate: String,
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphHardwarePlanBundleAsset {
    pub version_tag: String,
    pub stage: String,
    pub bundle_id: String,
    pub plans: Vec<GraphHardwarePlanAsset>,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphFormalAssetReturnPath {
    pub return_id: String,
    pub source_object_id: String,
    pub target_object_id: String,
    pub target_asset_path: String,
    pub artifact_kind: String,
    pub workflow_lane: String,
    pub require_lineage: bool,
    pub require_diagnostics: bool,
    pub integration_targets: Vec<String>,
    pub summary: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphCapabilityContract {
    pub capability: String,
    pub state: String,
    pub object_type: String,
    pub dependency: String,
    pub note: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphCapabilityCommitment {
    pub capability_id: String,
    pub display_name: String,
    #[serde(default)]
    pub covered_capabilities: Vec<String>,
    pub commitment: String,
    pub current_stage: String,
    pub mainline_decision_stage: String,
    pub disposition: String,
    #[serde(default)]
    pub served_workflows: Vec<String>,
    #[serde(default)]
    pub evidence_assets: Vec<String>,
    #[serde(default)]
    pub integration_targets: Vec<String>,
    pub summary: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphWorkflowLaneAsset {
    pub id: String,
    pub status: String,
    #[serde(default)]
    pub entrypoints: Vec<String>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphModuleRelationship {
    pub role: String,
    pub contract: String,
    pub note: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphSharedFoundationAlignment {
    pub runtime_error_model: String,
    pub allocator_and_object_pool: String,
    pub array_tensor_sparse_container: String,
    pub numeric_special_core: String,
    pub task_scheduler: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphStageDeliverable {
    pub deliverable_id: String,
    pub category: String,
    pub asset_path: String,
    pub stage: String,
    pub summary: String,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphStageChecklistAsset {
    pub checklist_id: String,
    pub area: String,
    pub objective: String,
    #[serde(default)]
    pub deliverables: Vec<String>,
    pub completion_signal: String,
    pub status: String,
    #[serde(default)]
    pub owner_workflows: Vec<String>,
    #[serde(default)]
    pub evidence_assets: Vec<String>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphBridgePlan {
    pub bridge_id: String,
    pub scope: String,
    pub allowed_stage: String,
    pub replacement_plan: String,
    pub exit_condition: String,
    pub validation_reference: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphPromotionRule {
    pub capability_id: String,
    pub current_state: String,
    pub target_state: String,
    pub target_stage: String,
    pub condition: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct GraphWorkspaceRoute {
    pub route_id: String,
    pub display_name: String,
    pub target: String,
    #[serde(default)]
    pub package_kinds: Vec<String>,
    #[serde(default)]
    pub required_objects: Vec<String>,
    #[serde(default)]
    pub workflow_lanes: Vec<String>,
    pub scheduler_lane: String,
    pub project_space_family: String,
    pub public: bool,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphExternalBridgePolicy {
    pub temporary_bridges_must_declare_scope: String,
    pub replacement_plan_required: String,
    pub core_storage_and_path_chain_stays_in_house: String,
}

#[derive(Debug, Clone, PartialEq)]
pub struct GraphWorkspaceRecord {
    pub artifact_family: String,
    pub artifact_kind: String,
    pub version_tag: String,
    pub payload: Value,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct GraphAssetDelta {
    pub asset: String,
    pub left_fingerprint: String,
    pub right_fingerprint: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct GraphAssetComparison {
    pub added: Vec<String>,
    pub removed: Vec<String>,
    pub changed: Vec<GraphAssetDelta>,
}

#[derive(Debug, Error)]
pub enum GraphFrozenAssetError {
    #[error("frozen asset `{0}` not found")]
    NotFound(String),
    #[error("failed to access graph asset path `{path}`: {source}")]
    Io {
        path: String,
        #[source]
        source: std::io::Error,
    },
    #[error("frozen asset `{name}` is not a supported `{expected}` asset (actual `{actual}`)")]
    TypeMismatch {
        name: String,
        expected: &'static str,
        actual: String,
    },
    #[error("failed to deserialize frozen asset `{name}`: {source}")]
    Deserialize {
        name: String,
        #[source]
        source: serde_json::Error,
    },
    #[error("frozen asset `{name}` failed validation: {reason}")]
    Validation { name: String, reason: String },
}

#[derive(Debug, Default, Deserialize)]
struct GraphFrozenAssetTypeProbe {
    #[serde(default)]
    metadata: GraphFrozenAssetMetadataTypeProbe,
    #[serde(default)]
    workspace_object_kind: String,
}

#[derive(Debug, Default, Deserialize)]
struct GraphFrozenAssetMetadataTypeProbe {
    #[serde(default)]
    object_kind: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphFormalObjectDescriptor {
    pub object_id: String,
    pub artifact_kind: String,
    pub asset_path: String,
    pub integration_targets: Vec<String>,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct GraphFoundationPacketAsset {
    pub packet: String,
    pub stage: String,
    pub version_semantics: String,
    #[serde(default)]
    pub public_capabilities: Vec<String>,
    #[serde(default)]
    pub internal_validation_only_capabilities: Vec<String>,
    #[serde(default)]
    pub capability_contracts: Vec<GraphCapabilityContract>,
    #[serde(default)]
    pub capability_commitments: Vec<GraphCapabilityCommitment>,
    #[serde(default)]
    pub workflows_served: Vec<GraphWorkflowLaneAsset>,
    #[serde(default)]
    pub module_relationships: HashMap<String, GraphModuleRelationship>,
    pub shared_foundation_alignment: GraphSharedFoundationAlignment,
    #[serde(default)]
    pub formal_objects: Vec<GraphFormalObjectDescriptor>,
    #[serde(default)]
    pub asset_index: Vec<GraphAssetIndexEntry>,
    #[serde(default)]
    pub stage_deliverables: Vec<GraphStageDeliverable>,
    #[serde(default)]
    pub bridge_plans: Vec<GraphBridgePlan>,
    #[serde(default)]
    pub promotion_rules: Vec<GraphPromotionRule>,
    #[serde(default)]
    pub asset_paths: Vec<String>,
    pub template_bundle_asset_path: String,
    pub public_sample_bundle_asset_path: String,
    pub acceptance_manifest_asset_path: String,
    pub table_contract_asset_path: String,
    #[serde(default)]
    pub integration_targets: Vec<String>,
    pub workspace_entry_id: String,
    pub hardware_plan_asset_path: String,
    #[serde(default)]
    pub stage_checklist: Vec<GraphStageChecklistAsset>,
    #[serde(default)]
    pub route_contracts: Vec<GraphWorkspaceRoute>,
    #[serde(default)]
    pub formal_asset_return_paths: Vec<GraphFormalAssetReturnPath>,
    #[serde(default)]
    pub hardware_evaluation_lanes: Vec<String>,
    pub external_bridge_policy: GraphExternalBridgePolicy,
    #[serde(default)]
    pub diagnostics: Vec<GraphDiagnosticRecord>,
}

pub fn hala_graph_frozen_asset_names() -> &'static [&'static str] {
    &HALA_GRAPH_FROZEN_ASSET_NAMES
}

pub fn hala_graph_frozen_asset_paths() -> &'static [&'static str] {
    &HALA_GRAPH_FROZEN_ASSET_PATHS
}

fn hala_graph_frozen_asset_index(name: &str) -> Option<usize> {
    HALA_GRAPH_FROZEN_ASSET_NAMES
        .iter()
        .position(|candidate| *candidate == name)
}

fn hala_graph_frozen_asset_at(index: usize) -> Option<&'static str> {
    match index {
        0 => Some(HALA_GRAPH_FOUNDATION_JSON),
        1 => Some(HALA_GRAPH_ACCEPTANCE_MANIFEST_JSON),
        2 => Some(HALA_GRAPH_TEMPLATE_BUNDLE_JSON),
        3 => Some(HALA_GRAPH_PUBLIC_SAMPLES_JSON),
        4 => Some(HALA_GRAPH_TABLE_CONTRACTS_JSON),
        5 => Some(HALA_GRAPH_HARDWARE_PLANS_JSON),
        6 => Some(HALA_GRAPH_KNOWLEDGE_TEMPLATE_JSON),
        7 => Some(HALA_GRAPH_TRANSPORT_REPLAY_TEMPLATE_JSON),
        8 => Some(HALA_GRAPH_COMMUNITY_TEMPLATE_JSON),
        9 => Some(HALA_GRAPH_KNOWLEDGE_WAREHOUSE_JSON),
        10 => Some(HALA_GRAPH_TRANSPORT_WAREHOUSE_JSON),
        11 => Some(HALA_GRAPH_TRANSPORT_REPLAY_JSON),
        12 => Some(HALA_GRAPH_TRANSPORT_REPLAYED_WAREHOUSE_JSON),
        13 => Some(HALA_GRAPH_TRANSPORT_PATH_TASK_JSON),
        14 => Some(HALA_GRAPH_TRANSPORT_FLOW_BENCHMARK_JSON),
        15 => Some(HALA_GRAPH_COMMUNITY_WAREHOUSE_JSON),
        16 => Some(HALA_GRAPH_COMMUNITY_REPORT_JSON),
        _ => None,
    }
}

pub fn hala_graph_frozen_asset_path(name: &str) -> Option<&'static str> {
    hala_graph_frozen_asset_index(name).map(|index| HALA_GRAPH_FROZEN_ASSET_PATHS[index])
}

pub fn hala_graph_frozen_asset(name: &str) -> Option<&'static str> {
    hala_graph_frozen_asset_index(name).and_then(hala_graph_frozen_asset_at)
}

fn hala_graph_asset_name_for_path(path: &str) -> Option<&'static str> {
    hala_graph_frozen_asset_paths()
        .iter()
        .position(|candidate| *candidate == path)
        .map(|index| hala_graph_frozen_asset_names()[index])
}

fn hala_graph_workspace_artifact_kind(name: &str, payload: &Value) -> String {
    match name {
        "foundation_packet" => "graph_foundation_packet".to_owned(),
        "acceptance_manifest" => "graph_acceptance_manifest".to_owned(),
        "template_bundle" => "graph_template_bundle".to_owned(),
        "public_samples" => "graph_public_sample_bundle".to_owned(),
        "table_contracts" => "graph_table_contract_bundle".to_owned(),
        "hardware_plans" => "graph_hardware_plan_bundle".to_owned(),
        "knowledge_graph_template" | "transport_replay_template" | "community_report_template" => {
            "graph_template_asset".to_owned()
        }
        _ => payload
            .get("workspace_object_kind")
            .and_then(Value::as_str)
            .or_else(|| {
                payload
                    .get("metadata")
                    .and_then(Value::as_object)
                    .and_then(|metadata| metadata.get("object_kind"))
                    .and_then(Value::as_str)
            })
            .unwrap_or("graph_unknown_asset")
            .to_owned(),
    }
}

fn hala_graph_workspace_version_tag(payload: &Value) -> String {
    payload
        .get("version_tag")
        .and_then(Value::as_str)
        .or_else(|| payload.get("version_semantics").and_then(Value::as_str))
        .unwrap_or(HALA_GRAPH_FOUNDATION_VERSION)
        .to_owned()
}

fn hala_graph_workspace_record(
    artifact_kind: &str,
    version_tag: &str,
    payload: Value,
) -> GraphWorkspaceRecord {
    GraphWorkspaceRecord {
        artifact_family: "graph".to_owned(),
        artifact_kind: artifact_kind.to_owned(),
        version_tag: version_tag.to_owned(),
        payload,
    }
}

fn hala_graph_report_workspace_record<T: Serialize>(
    artifact_kind: &str,
    version_tag: &str,
    payload: T,
) -> GraphWorkspaceRecord {
    hala_graph_workspace_record(
        artifact_kind,
        version_tag,
        serde_json::to_value(payload).expect("graph workspace report payload must serialize"),
    )
}

fn hala_graph_frozen_asset_payload(name: &str) -> Result<Value, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
        name: name.to_owned(),
        source,
    })
}

fn hala_graph_workspace_record_for_asset_name(
    name: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    let payload = hala_graph_frozen_asset_payload(name)?;
    let artifact_kind = hala_graph_workspace_artifact_kind(name, &payload);
    let version_tag = hala_graph_workspace_version_tag(&payload);
    Ok(hala_graph_workspace_record(
        &artifact_kind,
        &version_tag,
        payload,
    ))
}

fn hala_graph_workspace_record_for_asset_path(
    asset_path: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    let asset_name = hala_graph_asset_name_for_path(asset_path).ok_or_else(|| {
        GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!(
                "asset path `{}` is not registered as a frozen graph asset",
                asset_path
            ),
        }
    })?;
    hala_graph_workspace_record_for_asset_name(asset_name)
}

fn hala_graph_json_fingerprint(value: &Value) -> String {
    let canonical = serde_json::to_string(value).unwrap_or_default();
    let mut hasher = DefaultHasher::new();
    canonical.hash(&mut hasher);
    format!("{:016x}", hasher.finish())
}

fn hala_graph_frozen_asset_type(
    name: &str,
    asset_json: &str,
) -> Result<String, GraphFrozenAssetError> {
    let probe: GraphFrozenAssetTypeProbe =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    if !probe.metadata.object_kind.is_empty() {
        return Ok(probe.metadata.object_kind);
    }

    if !probe.workspace_object_kind.is_empty() {
        return Ok(probe.workspace_object_kind);
    }

    Ok("unknown".to_owned())
}

fn hala_graph_frozen_warehouse_by_object_id(
    object_id: &str,
) -> Result<Option<GraphWarehouseAsset>, GraphFrozenAssetError> {
    for name in HALA_GRAPH_FROZEN_WAREHOUSE_NAMES {
        let warehouse = hala_graph_frozen_warehouse(name)?;
        if warehouse.metadata.object_id == object_id {
            return Ok(Some(warehouse));
        }
    }

    Ok(None)
}

fn hala_graph_asset_index_by_object_id(
    object_id: &str,
) -> Result<Option<GraphAssetIndexEntry>, GraphFrozenAssetError> {
    let packet = hala_graph_frozen_foundation_packet("foundation_packet")?;
    Ok(packet
        .asset_index
        .into_iter()
        .find(|entry| entry.object_id == object_id))
}

fn hala_graph_frozen_path_task_by_source_object_id(
    object_id: &str,
) -> Result<Option<GraphPathAnalysisTaskAsset>, GraphFrozenAssetError> {
    for name in HALA_GRAPH_FROZEN_PATH_TASK_NAMES {
        let path_task = hala_graph_frozen_path_task(name)?;
        if path_task.source_object_id == object_id {
            return Ok(Some(path_task));
        }
    }

    Ok(None)
}

fn hala_graph_validate_frozen_warehouse(
    name: &str,
    registry_path: &str,
    warehouse: &GraphWarehouseAsset,
) -> Result<(), GraphFrozenAssetError> {
    if warehouse.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, warehouse.version_tag
            ),
        });
    }
    if warehouse.metadata.object_kind != HALA_GRAPH_WAREHOUSE_OBJECT_KIND {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_WAREHOUSE_OBJECT_KIND,
            actual: warehouse.metadata.object_kind.clone(),
        });
    }
    if warehouse.workspace_object_kind != HALA_GRAPH_WAREHOUSE_OBJECT_KIND {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "workspace_object_kind must be `{}`, got `{}`",
                HALA_GRAPH_WAREHOUSE_OBJECT_KIND, warehouse.workspace_object_kind
            ),
        });
    }
    if warehouse.formal_asset_path != registry_path {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "formal_asset_path must be `{}`, got `{}`",
                registry_path, warehouse.formal_asset_path
            ),
        });
    }
    if warehouse.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if warehouse.version_trace.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "version_trace must not be empty".to_owned(),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_dynamic_replay(
    name: &str,
    registry_path: &str,
    replay: &GraphDynamicReplayAsset,
) -> Result<(), GraphFrozenAssetError> {
    if replay.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, replay.version_tag
            ),
        });
    }
    if replay.metadata.object_kind != HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND,
            actual: replay.metadata.object_kind.clone(),
        });
    }
    if replay.formal_asset_path != registry_path {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "formal_asset_path must be `{}`, got `{}`",
                registry_path, replay.formal_asset_path
            ),
        });
    }
    if replay.base_object_id.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "base_object_id must not be empty".to_owned(),
        });
    }
    if replay.result_metadata.object_kind != HALA_GRAPH_WAREHOUSE_OBJECT_KIND {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "result_metadata.object_kind must be `{}`, got `{}`",
                HALA_GRAPH_WAREHOUSE_OBJECT_KIND, replay.result_metadata.object_kind
            ),
        });
    }
    if replay.result_acceptance_case_ids.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "result_acceptance_case_ids must not be empty".to_owned(),
        });
    }
    if replay.workflow_lanes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflow_lanes must not be empty".to_owned(),
        });
    }
    if replay.events.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "events must not be empty".to_owned(),
        });
    }
    if replay.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if replay.version_trace.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "version_trace must not be empty".to_owned(),
        });
    }
    if replay
        .events
        .windows(2)
        .any(|events| events[0].timestamp_us > events[1].timestamp_us)
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "events timestamps must be monotonic non-decreasing".to_owned(),
        });
    }
    if !replay.version_trace.iter().any(|step| {
        step.input_object_id == replay.base_object_id
            && step.output_object_id == replay.metadata.object_id
    }) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_trace must contain `{}` -> `{}` lineage step",
                replay.base_object_id, replay.metadata.object_id
            ),
        });
    }

    let base_warehouse = hala_graph_frozen_warehouse_by_object_id(&replay.base_object_id)?
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "base_object_id `{}` does not resolve to a frozen warehouse",
                replay.base_object_id
            ),
        })?;
    let replayed_warehouse = hala_graph_frozen_warehouse_by_object_id(
        &replay.result_metadata.object_id,
    )?
    .ok_or_else(|| GraphFrozenAssetError::Validation {
        name: name.to_owned(),
        reason: format!(
            "result_metadata.object_id `{}` does not resolve to a frozen warehouse",
            replay.result_metadata.object_id
        ),
    })?;

    if !replayed_warehouse.version_trace.iter().any(|step| {
        step.input_object_id == base_warehouse.metadata.object_id
            && step.output_object_id == replay.result_metadata.object_id
    }) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "replayed warehouse `{}` must record `{}` -> `{}` lineage",
                replay.result_metadata.object_id,
                base_warehouse.metadata.object_id,
                replay.result_metadata.object_id
            ),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_path_task(
    name: &str,
    registry_path: &str,
    path_task: &GraphPathAnalysisTaskAsset,
) -> Result<(), GraphFrozenAssetError> {
    if path_task.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, path_task.version_tag
            ),
        });
    }
    if path_task.metadata.object_kind != HALA_GRAPH_PATH_TASK_OBJECT_KIND {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_PATH_TASK_OBJECT_KIND,
            actual: path_task.metadata.object_kind.clone(),
        });
    }
    if path_task.formal_asset_path != registry_path {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "formal_asset_path must be `{}`, got `{}`",
                registry_path, path_task.formal_asset_path
            ),
        });
    }
    if path_task.source_object_id.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_object_id must not be empty".to_owned(),
        });
    }
    hala_graph_frozen_warehouse_by_object_id(&path_task.source_object_id)?.ok_or_else(|| {
        GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "source_object_id `{}` does not resolve to a frozen warehouse",
                path_task.source_object_id
            ),
        }
    })?;
    if path_task.workflow_lanes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflow_lanes must not be empty".to_owned(),
        });
    }
    if path_task.algorithm.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "algorithm must not be empty".to_owned(),
        });
    }
    if path_task.source_nodes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_nodes must not be empty".to_owned(),
        });
    }
    if path_task.distance_by_node.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "distance_by_node must not be empty".to_owned(),
        });
    }
    if !path_task
        .distance_by_node
        .contains_key(&path_task.target_node)
        && !path_task
            .parent_by_node
            .contains_key(&path_task.target_node)
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "target_node `{}` must appear in distance_by_node or parent_by_node",
                path_task.target_node
            ),
        });
    }
    for source_node in &path_task.source_nodes {
        if !path_task.distance_by_node.contains_key(source_node) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "source node `{}` must appear in distance_by_node",
                    source_node
                ),
            });
        }
    }
    if path_task.benchmark_group.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "benchmark_group must not be empty".to_owned(),
        });
    }
    if path_task.execution_chain.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "execution_chain must not be empty".to_owned(),
        });
    }
    if path_task.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if path_task.version_trace.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "version_trace must not be empty".to_owned(),
        });
    }
    if !path_task.version_trace.iter().any(|step| {
        step.input_object_id == path_task.source_object_id
            && step.output_object_id == path_task.metadata.object_id
    }) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_trace must contain `{}` -> `{}` lineage step",
                path_task.source_object_id, path_task.metadata.object_id
            ),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_flow_benchmark(
    name: &str,
    registry_path: &str,
    benchmark: &GraphFlowBenchmarkAsset,
) -> Result<(), GraphFrozenAssetError> {
    if benchmark.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, benchmark.version_tag
            ),
        });
    }
    if benchmark.metadata.object_kind != HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND,
            actual: benchmark.metadata.object_kind.clone(),
        });
    }
    if benchmark.formal_asset_path != registry_path {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "formal_asset_path must be `{}`, got `{}`",
                registry_path, benchmark.formal_asset_path
            ),
        });
    }
    if benchmark.source_object_id.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_object_id must not be empty".to_owned(),
        });
    }
    let source_warehouse = hala_graph_frozen_warehouse_by_object_id(&benchmark.source_object_id)?
        .ok_or_else(|| GraphFrozenAssetError::Validation {
        name: name.to_owned(),
        reason: format!(
            "source_object_id `{}` does not resolve to a frozen warehouse",
            benchmark.source_object_id
        ),
    })?;
    if benchmark.workflow_lanes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflow_lanes must not be empty".to_owned(),
        });
    }
    if !benchmark
        .workflow_lanes
        .iter()
        .any(|lane| lane == "path_and_flow_problem_solving")
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflow_lanes must include `path_and_flow_problem_solving`".to_owned(),
        });
    }
    if benchmark.algorithm.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "algorithm must not be empty".to_owned(),
        });
    }
    if benchmark.source_node == benchmark.sink_node {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_node and sink_node must be different".to_owned(),
        });
    }

    let source_node_ids: HashSet<usize> = source_warehouse
        .nodes
        .iter()
        .map(|node| node.node_id)
        .collect();
    if !source_node_ids.contains(&benchmark.source_node) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "source_node `{}` must exist in source warehouse `{}`",
                benchmark.source_node, benchmark.source_object_id
            ),
        });
    }
    if !source_node_ids.contains(&benchmark.sink_node) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "sink_node `{}` must exist in source warehouse `{}`",
                benchmark.sink_node, benchmark.source_object_id
            ),
        });
    }
    if !benchmark.max_flow_value.is_finite() || benchmark.max_flow_value < 0.0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "max_flow_value must be finite and non-negative".to_owned(),
        });
    }
    if !benchmark.min_cut_value.is_finite() || benchmark.min_cut_value < 0.0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "min_cut_value must be finite and non-negative".to_owned(),
        });
    }
    if (benchmark.max_flow_value - benchmark.min_cut_value).abs() > 1.0e-12 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "max_flow_value and min_cut_value must satisfy the frozen min-cut equality"
                .to_owned(),
        });
    }
    if benchmark.source_partition_nodes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_partition_nodes must not be empty".to_owned(),
        });
    }
    if benchmark.sink_partition_nodes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "sink_partition_nodes must not be empty".to_owned(),
        });
    }
    let source_partition: HashSet<usize> =
        benchmark.source_partition_nodes.iter().copied().collect();
    let sink_partition: HashSet<usize> = benchmark.sink_partition_nodes.iter().copied().collect();
    if source_partition.len() != benchmark.source_partition_nodes.len() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_partition_nodes must not contain duplicates".to_owned(),
        });
    }
    if sink_partition.len() != benchmark.sink_partition_nodes.len() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "sink_partition_nodes must not contain duplicates".to_owned(),
        });
    }
    if source_partition
        .iter()
        .chain(sink_partition.iter())
        .any(|node_id| !source_node_ids.contains(node_id))
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "flow partitions must only reference nodes from source warehouse `{}`",
                benchmark.source_object_id
            ),
        });
    }
    if !source_partition.is_disjoint(&sink_partition) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source and sink partitions must be disjoint".to_owned(),
        });
    }
    let partition_union: HashSet<usize> =
        source_partition.union(&sink_partition).copied().collect();
    if partition_union != source_node_ids {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "flow partitions must cover all nodes from source warehouse `{}`",
                benchmark.source_object_id
            ),
        });
    }
    if benchmark.push_count == 0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "push_count must be positive".to_owned(),
        });
    }
    if benchmark.pop_count == 0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "pop_count must be positive".to_owned(),
        });
    }
    if benchmark.relax_count == 0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "relax_count must be positive".to_owned(),
        });
    }
    if benchmark.augment_count == 0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "augment_count must be positive".to_owned(),
        });
    }
    if benchmark.benchmark_group.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "benchmark_group must not be empty".to_owned(),
        });
    }
    if benchmark.execution_chain.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "execution_chain must not be empty".to_owned(),
        });
    }
    let expected_flow_steps = [
        "warehouse_loaded",
        "replay_applied",
        "csr_csc_ready",
        "max_flow_completed",
        "min_cut_completed",
    ];
    if benchmark.execution_chain.len() < expected_flow_steps.len()
        || !benchmark
            .execution_chain
            .iter()
            .map(String::as_str)
            .eq(expected_flow_steps.iter().copied())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "execution_chain must match the frozen flow pipeline `{:?}`",
                expected_flow_steps
            ),
        });
    }
    if benchmark.status.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "status must not be empty".to_owned(),
        });
    }
    if benchmark.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if benchmark.version_trace.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "version_trace must not be empty".to_owned(),
        });
    }
    if !benchmark.version_trace.iter().any(|step| {
        step.input_object_id == benchmark.source_object_id
            && step.output_object_id == benchmark.metadata.object_id
    }) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_trace must contain `{}` -> `{}` lineage step",
                benchmark.source_object_id, benchmark.metadata.object_id
            ),
        });
    }

    let paired_path_task = hala_graph_frozen_path_task_by_source_object_id(
        &benchmark.source_object_id,
    )?
    .ok_or_else(|| GraphFrozenAssetError::Validation {
        name: name.to_owned(),
        reason: format!(
            "flow benchmark must pair with a frozen path task for source warehouse `{}`",
            benchmark.source_object_id
        ),
    })?;
    if benchmark.benchmark_group != paired_path_task.benchmark_group {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "benchmark_group `{}` must match paired path task benchmark group `{}`",
                benchmark.benchmark_group, paired_path_task.benchmark_group
            ),
        });
    }
    if benchmark.execution_chain[..3]
        != paired_path_task.execution_chain[..3.min(paired_path_task.execution_chain.len())]
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "execution_chain must reuse the frozen warehouse/replay/compression prefix from the paired path task".to_owned(),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_community_report(
    name: &str,
    registry_path: &str,
    report: &GraphCommunityDiscoveryReportAsset,
) -> Result<(), GraphFrozenAssetError> {
    if report.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, report.version_tag
            ),
        });
    }
    if report.metadata.object_kind != HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND,
            actual: report.metadata.object_kind.clone(),
        });
    }
    if report.formal_asset_path != registry_path {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "formal_asset_path must be `{}`, got `{}`",
                registry_path, report.formal_asset_path
            ),
        });
    }
    if report.source_object_id.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "source_object_id must not be empty".to_owned(),
        });
    }
    let source_warehouse = hala_graph_frozen_warehouse_by_object_id(&report.source_object_id)?
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "source_object_id `{}` does not resolve to a frozen warehouse",
                report.source_object_id
            ),
        })?;
    if report.workflow_lanes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflow_lanes must not be empty".to_owned(),
        });
    }
    if report.algorithm.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "algorithm must not be empty".to_owned(),
        });
    }
    if report.membership_by_node.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "membership_by_node must not be empty".to_owned(),
        });
    }
    if report.community_count == 0 {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "community_count must be positive".to_owned(),
        });
    }
    if report.status.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "status must not be empty".to_owned(),
        });
    }
    if report.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if report.version_trace.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "version_trace must not be empty".to_owned(),
        });
    }

    let source_node_ids: HashSet<usize> = source_warehouse
        .nodes
        .iter()
        .map(|node| node.node_id)
        .collect();
    if source_node_ids.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "source warehouse `{}` must contain nodes",
                report.source_object_id
            ),
        });
    }
    for node_id in report.membership_by_node.keys() {
        if !source_node_ids.contains(node_id) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "membership_by_node references node `{}` outside source warehouse `{}`",
                    node_id, report.source_object_id
                ),
            });
        }
    }
    if report.membership_by_node.len() != source_node_ids.len() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "membership_by_node must cover all {} source warehouse nodes, got {}",
                source_node_ids.len(),
                report.membership_by_node.len()
            ),
        });
    }

    let distinct_communities: HashSet<usize> =
        report.membership_by_node.values().copied().collect();
    if distinct_communities.len() != report.community_count {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "community_count must equal the distinct membership count (expected {}, got {})",
                distinct_communities.len(),
                report.community_count
            ),
        });
    }
    for edge in &report.bridge_edges {
        if !source_node_ids.contains(&edge[0]) || !source_node_ids.contains(&edge[1]) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "bridge edge [{}, {}] must reference nodes from source warehouse `{}`",
                    edge[0], edge[1], report.source_object_id
                ),
            });
        }
    }
    if !report.version_trace.iter().any(|step| {
        step.input_object_id == report.source_object_id
            && step.output_object_id == report.metadata.object_id
    }) {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_trace must contain `{}` -> `{}` lineage step",
                report.source_object_id, report.metadata.object_id
            ),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_hardware_plan_bundle(
    name: &str,
    bundle: &GraphHardwarePlanBundleAsset,
) -> Result<(), GraphFrozenAssetError> {
    if bundle.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, bundle.version_tag
            ),
        });
    }
    if bundle.stage != "base_freeze" {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!("stage must be `base_freeze`, got `{}`", bundle.stage),
        });
    }
    if bundle.bundle_id != HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "bundle_id must be `{}`, got `{}`",
                HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID, bundle.bundle_id
            ),
        });
    }
    if bundle.plans.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "plans must not be empty".to_owned(),
        });
    }

    let mut lane_ids = HashSet::new();
    for plan in &bundle.plans {
        if plan.lane_id.trim().is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "lane_id must not be empty".to_owned(),
            });
        }
        if !lane_ids.insert(plan.lane_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("lane_id `{}` must be unique", plan.lane_id),
            });
        }
        if plan.display_name.trim().is_empty()
            || plan.target_capability.trim().is_empty()
            || plan.target_stage.trim().is_empty()
            || plan.scheduler_lane.trim().is_empty()
            || plan.acceleration_path.trim().is_empty()
            || plan.stable_fallback.trim().is_empty()
            || plan.promotion_gate.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "plan `{}` must keep display, target, scheduler, acceleration, fallback, and promotion fields populated",
                    plan.lane_id
                ),
            });
        }
        if plan.diagnostics.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("plan `{}` diagnostics must not be empty", plan.lane_id),
            });
        }
    }

    Ok(())
}

fn hala_graph_validate_frozen_foundation_packet(
    name: &str,
    packet: &GraphFoundationPacketAsset,
) -> Result<(), GraphFrozenAssetError> {
    if packet.packet != HALA_GRAPH_FOUNDATION_PACKET_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "packet must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_PACKET_ID, packet.packet
            ),
        });
    }
    if packet.version_semantics != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_semantics must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, packet.version_semantics
            ),
        });
    }
    if packet.stage != HALA_GRAPH_FOUNDATION_STAGE {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "stage must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_STAGE, packet.stage
            ),
        });
    }
    if !packet
        .public_capabilities
        .iter()
        .map(String::as_str)
        .eq(HALA_GRAPH_PUBLIC_CAPABILITIES.iter().copied())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "public_capabilities must stay aligned with the frozen public capability list"
                .to_owned(),
        });
    }
    if !packet
        .internal_validation_only_capabilities
        .iter()
        .map(String::as_str)
        .eq(HALA_GRAPH_INTERNAL_VALIDATION_CAPABILITIES.iter().copied())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason:
                "internal_validation_only_capabilities must stay aligned with the frozen validation capability list"
                    .to_owned(),
        });
    }
    if packet.capability_contracts.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "capability_contracts must not be empty".to_owned(),
        });
    }
    if packet.capability_commitments.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "capability_commitments must not be empty".to_owned(),
        });
    }
    if packet.workflows_served.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workflows_served must not be empty".to_owned(),
        });
    }
    if packet.module_relationships.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "module_relationships must not be empty".to_owned(),
        });
    }
    if packet.stage_deliverables.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "stage_deliverables must not be empty".to_owned(),
        });
    }
    if packet.bridge_plans.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "bridge_plans must not be empty".to_owned(),
        });
    }
    if packet.promotion_rules.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "promotion_rules must not be empty".to_owned(),
        });
    }
    if packet.asset_paths.len() != HALA_GRAPH_FROZEN_ASSET_PATHS.len()
        || packet.asset_paths.iter().any(|path| path.trim().is_empty())
        || packet.asset_paths.iter().collect::<HashSet<_>>().len() != packet.asset_paths.len()
        || packet
            .asset_paths
            .iter()
            .map(String::as_str)
            .collect::<HashSet<_>>()
            != HALA_GRAPH_FROZEN_ASSET_PATHS
                .iter()
                .copied()
                .collect::<HashSet<_>>()
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "asset_paths must stay aligned with the frozen asset registry".to_owned(),
        });
    }
    if packet.template_bundle_asset_path != HALA_GRAPH_FROZEN_ASSET_PATHS[2]
        || packet.public_sample_bundle_asset_path != HALA_GRAPH_FROZEN_ASSET_PATHS[3]
        || packet.acceptance_manifest_asset_path != HALA_GRAPH_FROZEN_ASSET_PATHS[1]
        || packet.table_contract_asset_path != HALA_GRAPH_FROZEN_ASSET_PATHS[4]
        || packet.hardware_plan_asset_path != HALA_GRAPH_FROZEN_ASSET_PATHS[5]
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason:
                "foundation bundle asset-path pointers must stay aligned with the frozen registry"
                    .to_owned(),
        });
    }
    if packet.integration_targets.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "integration_targets must not be empty".to_owned(),
        });
    }
    if packet
        .integration_targets
        .iter()
        .any(|target| target.trim().is_empty())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "integration_targets must not contain empty entries".to_owned(),
        });
    }
    if packet
        .shared_foundation_alignment
        .runtime_error_model
        .trim()
        .is_empty()
        || packet
            .shared_foundation_alignment
            .allocator_and_object_pool
            .trim()
            .is_empty()
        || packet
            .shared_foundation_alignment
            .array_tensor_sparse_container
            .trim()
            .is_empty()
        || packet
            .shared_foundation_alignment
            .numeric_special_core
            .trim()
            .is_empty()
        || packet
            .shared_foundation_alignment
            .task_scheduler
            .trim()
            .is_empty()
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "shared_foundation_alignment must keep all frozen alignment fields populated"
                .to_owned(),
        });
    }
    if packet.workspace_entry_id.trim().is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "workspace_entry_id must not be empty".to_owned(),
        });
    }
    if packet.hardware_evaluation_lanes.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "hardware_evaluation_lanes must not be empty".to_owned(),
        });
    }
    if packet
        .hardware_evaluation_lanes
        .iter()
        .any(|lane| lane.trim().is_empty())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "hardware_evaluation_lanes must not contain empty entries".to_owned(),
        });
    }
    if packet.formal_objects.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "formal_objects must not be empty".to_owned(),
        });
    }
    if packet.asset_index.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "asset_index must not be empty".to_owned(),
        });
    }
    if packet.stage_checklist.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "stage_checklist must not be empty".to_owned(),
        });
    }
    if packet.formal_asset_return_paths.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "formal_asset_return_paths must not be empty".to_owned(),
        });
    }
    if packet.route_contracts.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "route_contracts must not be empty".to_owned(),
        });
    }
    if packet
        .external_bridge_policy
        .temporary_bridges_must_declare_scope
        .trim()
        .is_empty()
        || packet
            .external_bridge_policy
            .replacement_plan_required
            .trim()
            .is_empty()
        || packet
            .external_bridge_policy
            .core_storage_and_path_chain_stays_in_house
            .trim()
            .is_empty()
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "external_bridge_policy must keep all frozen bridge-policy fields populated"
                .to_owned(),
        });
    }
    if packet.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }

    let packet_targets: HashSet<&str> = packet
        .integration_targets
        .iter()
        .map(String::as_str)
        .collect();
    let frozen_capabilities: HashSet<&str> = packet
        .public_capabilities
        .iter()
        .chain(packet.internal_validation_only_capabilities.iter())
        .map(String::as_str)
        .collect();
    let mut contract_capabilities = HashSet::new();
    for contract in &packet.capability_contracts {
        if contract.capability.trim().is_empty()
            || contract.state.trim().is_empty()
            || contract.object_type.trim().is_empty()
            || contract.dependency.trim().is_empty()
            || contract.note.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "capability_contracts must keep capability, state, object_type, dependency, and note populated"
                    .to_owned(),
            });
        }
        if !contract_capabilities.insert(contract.capability.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "capability contract `{}` must be unique",
                    contract.capability
                ),
            });
        }
    }
    let mut workflow_ids = HashSet::new();
    for workflow in &packet.workflows_served {
        if workflow.id.trim().is_empty()
            || workflow.status.trim().is_empty()
            || workflow.entrypoints.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "workflows_served entries must keep id, status, and entrypoints populated"
                    .to_owned(),
            });
        }
        if !workflow_ids.insert(workflow.id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("workflow `{}` must be unique", workflow.id),
            });
        }
        if workflow
            .entrypoints
            .iter()
            .any(|entrypoint| entrypoint.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("workflow `{}` contains empty entrypoints", workflow.id),
            });
        }
    }
    let mut commitment_ids = HashSet::new();
    for commitment in &packet.capability_commitments {
        if commitment.capability_id.trim().is_empty()
            || commitment.display_name.trim().is_empty()
            || commitment.commitment.trim().is_empty()
            || commitment.current_stage.trim().is_empty()
            || commitment.mainline_decision_stage.trim().is_empty()
            || commitment.disposition.trim().is_empty()
            || commitment.summary.trim().is_empty()
            || commitment.covered_capabilities.is_empty()
            || commitment.served_workflows.is_empty()
            || commitment.evidence_assets.is_empty()
            || commitment.integration_targets.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "capability_commitments must keep identity, summary, workflow, evidence, and integration fields populated"
                    .to_owned(),
            });
        }
        if !commitment_ids.insert(commitment.capability_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "capability commitment `{}` must be unique",
                    commitment.capability_id
                ),
            });
        }
        if commitment
            .covered_capabilities
            .iter()
            .any(|capability| capability.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "capability commitment `{}` contains empty covered capabilities",
                    commitment.capability_id
                ),
            });
        }
        for workflow in &commitment.served_workflows {
            if !workflow_ids.contains(workflow.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "capability commitment `{}` references unknown workflow `{}`",
                        commitment.capability_id, workflow
                    ),
                });
            }
        }
        for asset_path in &commitment.evidence_assets {
            if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&asset_path.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "capability commitment `{}` evidence asset `{}` is not registered as a frozen graph asset",
                        commitment.capability_id, asset_path
                    ),
                });
            }
        }
        for integration_target in &commitment.integration_targets {
            if !packet_targets.contains(integration_target.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "capability commitment `{}` integration target `{}` falls outside the frozen packet",
                        commitment.capability_id, integration_target
                    ),
                });
            }
        }
    }
    for (relationship_id, relationship) in &packet.module_relationships {
        if relationship_id.trim().is_empty()
            || relationship.role.trim().is_empty()
            || relationship.contract.trim().is_empty()
            || relationship.note.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "module_relationships must keep id, role, contract, and note populated"
                    .to_owned(),
            });
        }
    }
    let mut deliverable_ids = HashSet::new();
    for deliverable in &packet.stage_deliverables {
        if deliverable.deliverable_id.trim().is_empty()
            || deliverable.category.trim().is_empty()
            || deliverable.asset_path.trim().is_empty()
            || deliverable.stage.trim().is_empty()
            || deliverable.summary.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "stage_deliverables must keep id, category, asset_path, stage, and summary populated"
                    .to_owned(),
            });
        }
        if !deliverable_ids.insert(deliverable.deliverable_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage deliverable `{}` must be unique",
                    deliverable.deliverable_id
                ),
            });
        }
        if deliverable.stage != packet.stage {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage deliverable `{}` must stay on stage `{}`",
                    deliverable.deliverable_id, packet.stage
                ),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&deliverable.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage deliverable `{}` asset_path `{}` is not registered as a frozen graph asset",
                    deliverable.deliverable_id, deliverable.asset_path
                ),
            });
        }
    }
    let mut bridge_ids = HashSet::new();
    for bridge_plan in &packet.bridge_plans {
        if bridge_plan.bridge_id.trim().is_empty()
            || bridge_plan.scope.trim().is_empty()
            || bridge_plan.allowed_stage.trim().is_empty()
            || bridge_plan.replacement_plan.trim().is_empty()
            || bridge_plan.exit_condition.trim().is_empty()
            || bridge_plan.validation_reference.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "bridge_plans must keep id, scope, stage, replacement, exit, and validation fields populated"
                    .to_owned(),
            });
        }
        if !bridge_ids.insert(bridge_plan.bridge_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("bridge plan `{}` must be unique", bridge_plan.bridge_id),
            });
        }
    }
    let mut promotion_capabilities = HashSet::new();
    for promotion_rule in &packet.promotion_rules {
        if promotion_rule.capability_id.trim().is_empty()
            || promotion_rule.current_state.trim().is_empty()
            || promotion_rule.target_state.trim().is_empty()
            || promotion_rule.target_stage.trim().is_empty()
            || promotion_rule.condition.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason:
                    "promotion_rules must keep capability, state, stage, and condition populated"
                        .to_owned(),
            });
        }
        if !promotion_capabilities.insert(promotion_rule.capability_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "promotion rule `{}` must be unique",
                    promotion_rule.capability_id
                ),
            });
        }
        if !frozen_capabilities.contains(promotion_rule.capability_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "promotion rule `{}` must reference a frozen public or validation capability",
                    promotion_rule.capability_id
                ),
            });
        }
    }
    let mut formal_object_ids = HashSet::new();
    let mut formal_object_asset_paths = HashSet::new();
    for object in &packet.formal_objects {
        if object.object_id.trim().is_empty()
            || object.artifact_kind.trim().is_empty()
            || object.asset_path.trim().is_empty()
            || object.integration_targets.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "formal_objects must keep object, kind, asset, and integration target fields populated"
                    .to_owned(),
            });
        }
        if !formal_object_ids.insert(object.object_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("formal object `{}` must be unique", object.object_id),
            });
        }
        if !formal_object_asset_paths.insert(object.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "formal object asset_path `{}` must be unique",
                    object.asset_path
                ),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&object.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "formal object `{}` asset_path `{}` is not registered as a frozen graph asset",
                    object.object_id, object.asset_path
                ),
            });
        }
        for integration_target in &object.integration_targets {
            let integration_target = integration_target.as_str();
            if integration_target.trim().is_empty() {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "formal object `{}` contains empty integration targets",
                        object.object_id
                    ),
                });
            }
            if !packet_targets.contains(integration_target) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "formal object `{}` integration target `{}` falls outside the frozen packet",
                        object.object_id, integration_target
                    ),
                });
            }
        }
    }
    let formal_objects_by_id: HashMap<&str, &GraphFormalObjectDescriptor> = packet
        .formal_objects
        .iter()
        .map(|object| (object.object_id.as_str(), object))
        .collect();
    let mut asset_index_object_ids = HashSet::new();
    let mut asset_index_paths = HashSet::new();
    for entry in &packet.asset_index {
        if entry.object_id.trim().is_empty()
            || entry.artifact_kind.trim().is_empty()
            || entry.asset_path.trim().is_empty()
            || entry.scenario.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason:
                    "asset_index entries must keep object, kind, asset path, and scenario populated"
                        .to_owned(),
            });
        }
        if !asset_index_object_ids.insert(entry.object_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("asset_index object_id `{}` must be unique", entry.object_id),
            });
        }
        if !asset_index_paths.insert(entry.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_index asset_path `{}` must be unique",
                    entry.asset_path
                ),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&entry.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_index entry `{}` asset_path `{}` is not registered as a frozen graph asset",
                    entry.object_id, entry.asset_path
                ),
            });
        }
        let formal_object = formal_objects_by_id
            .get(entry.object_id.as_str())
            .ok_or_else(|| GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_index entry `{}` does not resolve to a frozen formal object",
                    entry.object_id
                ),
            })?;
        if formal_object.artifact_kind != entry.artifact_kind {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_index entry `{}` kind `{}` must match formal object kind `{}`",
                    entry.object_id, entry.artifact_kind, formal_object.artifact_kind
                ),
            });
        }
        if formal_object.asset_path != entry.asset_path {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_index entry `{}` asset_path `{}` must match formal object asset `{}`",
                    entry.object_id, entry.asset_path, formal_object.asset_path
                ),
            });
        }
    }
    if asset_index_object_ids != formal_object_ids {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "asset_index must cover every frozen formal object exactly once".to_owned(),
        });
    }
    let mut route_ids = HashSet::new();
    for route in &packet.route_contracts {
        if route.route_id.trim().is_empty()
            || route.display_name.trim().is_empty()
            || route.target.trim().is_empty()
            || route.scheduler_lane.trim().is_empty()
            || route.project_space_family.trim().is_empty()
            || route.package_kinds.is_empty()
            || route.required_objects.is_empty()
            || route.workflow_lanes.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "route_contracts must keep id, display, target, package, object, workflow, scheduler, and project-space fields populated"
                    .to_owned(),
            });
        }
        if !route_ids.insert(route.route_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("route contract `{}` must be unique", route.route_id),
            });
        }
        if !packet_targets.contains(route.target.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "route contract `{}` target `{}` falls outside the frozen packet",
                    route.route_id, route.target
                ),
            });
        }
        if route
            .package_kinds
            .iter()
            .any(|package_kind| package_kind.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "route contract `{}` contains empty package kinds",
                    route.route_id
                ),
            });
        }
        for required_object in &route.required_objects {
            if !formal_objects_by_id.contains_key(required_object.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "route contract `{}` required object `{}` is not a frozen formal object",
                        route.route_id, required_object
                    ),
                });
            }
        }
        for workflow in &route.workflow_lanes {
            if !workflow_ids.contains(workflow.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "route contract `{}` references unknown workflow `{}`",
                        route.route_id, workflow
                    ),
                });
            }
        }
    }
    let mut checklist_ids = HashSet::new();
    for checklist in &packet.stage_checklist {
        if checklist.checklist_id.trim().is_empty()
            || checklist.area.trim().is_empty()
            || checklist.objective.trim().is_empty()
            || checklist.completion_signal.trim().is_empty()
            || checklist.status.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "stage_checklist entries must keep id, area, objective, completion, and status populated"
                    .to_owned(),
            });
        }
        if !checklist_ids.insert(checklist.checklist_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` must be unique",
                    checklist.checklist_id
                ),
            });
        }
        if checklist.deliverables.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` deliverables must not be empty",
                    checklist.checklist_id
                ),
            });
        }
        if checklist
            .deliverables
            .iter()
            .any(|deliverable| deliverable.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` contains empty deliverables",
                    checklist.checklist_id
                ),
            });
        }
        if checklist.owner_workflows.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` owner_workflows must not be empty",
                    checklist.checklist_id
                ),
            });
        }
        if checklist
            .owner_workflows
            .iter()
            .any(|workflow| workflow.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` contains empty owner workflows",
                    checklist.checklist_id
                ),
            });
        }
        if checklist.evidence_assets.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "stage checklist `{}` evidence_assets must not be empty",
                    checklist.checklist_id
                ),
            });
        }
        for asset_path in &checklist.evidence_assets {
            if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&asset_path.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "stage checklist `{}` evidence asset `{}` is not registered as a frozen graph asset",
                        checklist.checklist_id, asset_path
                    ),
                });
            }
        }
    }
    let mut return_ids = HashSet::new();

    for return_path in &packet.formal_asset_return_paths {
        if return_path.return_id.trim().is_empty()
            || return_path.source_object_id.trim().is_empty()
            || return_path.target_object_id.trim().is_empty()
            || return_path.target_asset_path.trim().is_empty()
            || return_path.artifact_kind.trim().is_empty()
            || return_path.workflow_lane.trim().is_empty()
            || return_path.summary.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "formal asset return path fields must stay populated".to_owned(),
            });
        }
        if !return_ids.insert(return_path.return_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("return_id `{}` must be unique", return_path.return_id),
            });
        }
        if !return_path.require_lineage || !return_path.require_diagnostics {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` must require both lineage and diagnostics",
                    return_path.return_id
                ),
            });
        }
        if return_path.integration_targets.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` integration_targets must not be empty",
                    return_path.return_id
                ),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&return_path.target_asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` target_asset_path `{}` is not registered as a frozen graph asset",
                    return_path.return_id, return_path.target_asset_path
                ),
            });
        }

        let source_object = formal_objects_by_id
            .get(return_path.source_object_id.as_str())
            .ok_or_else(|| GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` source_object_id `{}` is not a frozen formal object",
                    return_path.return_id, return_path.source_object_id
                ),
            })?;
        let target_object = formal_objects_by_id
            .get(return_path.target_object_id.as_str())
            .ok_or_else(|| GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` target_object_id `{}` is not a frozen formal object",
                    return_path.return_id, return_path.target_object_id
                ),
            })?;

        if target_object.asset_path != return_path.target_asset_path {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` target_asset_path must match frozen formal object asset `{}`",
                    return_path.return_id, target_object.asset_path
                ),
            });
        }
        if target_object.artifact_kind != return_path.artifact_kind {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "return path `{}` artifact_kind `{}` must match target formal object kind `{}`",
                    return_path.return_id, return_path.artifact_kind, target_object.artifact_kind
                ),
            });
        }

        let source_targets: HashSet<&str> = source_object
            .integration_targets
            .iter()
            .map(String::as_str)
            .collect();
        let target_targets: HashSet<&str> = target_object
            .integration_targets
            .iter()
            .map(String::as_str)
            .collect();

        for integration_target in &return_path.integration_targets {
            let integration_target = integration_target.as_str();
            if !packet_targets.contains(integration_target) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "return path `{}` integration target `{}` falls outside the frozen packet",
                        return_path.return_id, integration_target
                    ),
                });
            }
            if !source_targets.contains(integration_target)
                || !target_targets.contains(integration_target)
            {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "return path `{}` integration target `{}` must stay aligned with both source and target formal objects",
                        return_path.return_id, integration_target
                    ),
                });
            }
        }
    }

    Ok(())
}

fn hala_graph_validate_frozen_template_bundle(
    name: &str,
    bundle: &GraphTemplateBundleAsset,
) -> Result<(), GraphFrozenAssetError> {
    if bundle.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, bundle.version_tag
            ),
        });
    }
    if bundle.stage != HALA_GRAPH_FOUNDATION_STAGE {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "stage must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_STAGE, bundle.stage
            ),
        });
    }
    if bundle.bundle_id != HALA_GRAPH_TEMPLATE_BUNDLE_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "bundle_id must be `{}`, got `{}`",
                HALA_GRAPH_TEMPLATE_BUNDLE_ID, bundle.bundle_id
            ),
        });
    }
    if bundle.deliverable_id != "graph_template_bundle" {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "deliverable_id must be `graph_template_bundle`, got `{}`",
                bundle.deliverable_id
            ),
        });
    }
    if bundle.integration_targets.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "integration_targets must not be empty".to_owned(),
        });
    }
    if bundle.templates.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "templates must not be empty".to_owned(),
        });
    }
    if bundle.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }

    let mut template_ids = HashSet::new();
    let mut asset_paths = HashSet::new();
    for template in &bundle.templates {
        if template.template_id.trim().is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "template_id must not be empty".to_owned(),
            });
        }
        if !template_ids.insert(template.template_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("template_id `{}` must be unique", template.template_id),
            });
        }
        if !asset_paths.insert(template.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_path `{}` must be unique across templates",
                    template.asset_path
                ),
            });
        }
        if template.display_name.trim().is_empty()
            || template.scenario.trim().is_empty()
            || template.workflow_lane.trim().is_empty()
            || template.asset_path.trim().is_empty()
            || template.primary_object_id.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "template `{}` must keep display, scenario, workflow, asset path, and primary object fields populated",
                    template.template_id
                ),
            });
        }
        if template.required_objects.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "template `{}` required_objects must not be empty",
                    template.template_id
                ),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&template.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "template `{}` asset_path `{}` is not registered as a frozen graph asset",
                    template.template_id, template.asset_path
                ),
            });
        }
    }

    Ok(())
}

fn hala_graph_field_signature(
    fields: &[GraphFieldDescriptor],
) -> Vec<(String, String, String, String, String)> {
    fields
        .iter()
        .map(|field| {
            (
                field.name.clone(),
                field.kind.clone(),
                field.unit.clone(),
                field.encoding.clone(),
                field.precision.clone(),
            )
        })
        .collect()
}

fn hala_graph_table_contract_ready_for_warehouse(
    object_id: &str,
    contracts: &[GraphTableContractAsset],
) -> Result<bool, GraphFrozenAssetError> {
    let Some(warehouse) = hala_graph_frozen_warehouse_by_object_id(object_id)? else {
        return Ok(false);
    };

    let required_consumers: HashSet<&str> = [
        "unified_visualization",
        "unified_report",
        "unified_database",
    ]
    .into_iter()
    .collect();
    let node_contract = contracts.iter().find(|contract| {
        contract.table_role == "node_table"
            && contract
                .object_ids
                .iter()
                .any(|candidate| candidate == object_id)
    });
    let edge_contract = contracts.iter().find(|contract| {
        contract.table_role == "edge_table"
            && contract
                .object_ids
                .iter()
                .any(|candidate| candidate == object_id)
    });

    for (expected_role, warehouse_fields, contract) in [
        ("node_table", &warehouse.node_fields, node_contract),
        ("edge_table", &warehouse.edge_fields, edge_contract),
    ] {
        let Some(contract) = contract else {
            return Ok(false);
        };
        if contract.table_role != expected_role
            || contract.storage_format != "parquet"
            || contract.schema_version == 0
            || contract.metadata_version == 0
        {
            return Ok(false);
        }
        let consumer_set: HashSet<&str> = contract
            .required_consumers
            .iter()
            .map(String::as_str)
            .collect();
        if !required_consumers.is_subset(&consumer_set) {
            return Ok(false);
        }
        if hala_graph_field_signature(warehouse_fields)
            != hala_graph_field_signature(&contract.fields)
        {
            return Ok(false);
        }
    }

    Ok(true)
}

fn hala_graph_validate_frozen_table_contract_bundle(
    name: &str,
    bundle: &GraphTableContractBundleAsset,
) -> Result<(), GraphFrozenAssetError> {
    if bundle.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, bundle.version_tag
            ),
        });
    }
    if bundle.stage != HALA_GRAPH_FOUNDATION_STAGE {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "stage must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_STAGE, bundle.stage
            ),
        });
    }
    if bundle.bundle_id != HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "bundle_id must be `{}`, got `{}`",
                HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID, bundle.bundle_id
            ),
        });
    }
    if bundle.contracts.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "contracts must not be empty".to_owned(),
        });
    }

    let required_consumers: HashSet<&str> = [
        "unified_visualization",
        "unified_report",
        "unified_database",
    ]
    .into_iter()
    .collect();
    let warehouse_object_ids: Vec<String> = HALA_GRAPH_FROZEN_WAREHOUSE_NAMES
        .iter()
        .map(|asset_name| hala_graph_frozen_warehouse(asset_name))
        .collect::<Result<Vec<_>, _>>()?
        .into_iter()
        .map(|warehouse| warehouse.metadata.object_id)
        .collect();
    let warehouse_object_id_set: HashSet<&str> =
        warehouse_object_ids.iter().map(String::as_str).collect();
    let mut contract_ids = HashSet::new();

    for contract in &bundle.contracts {
        if contract.contract_id.trim().is_empty()
            || contract.display_name.trim().is_empty()
            || contract.scenario.trim().is_empty()
            || contract.table_role.trim().is_empty()
            || contract.storage_format.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "table contract identity and storage fields must stay populated".to_owned(),
            });
        }
        if !contract_ids.insert(contract.contract_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("contract_id `{}` must be unique", contract.contract_id),
            });
        }
        if contract.table_role != "node_table" && contract.table_role != "edge_table" {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` table_role must be `node_table` or `edge_table`",
                    contract.contract_id
                ),
            });
        }
        if contract.storage_format != "parquet" {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` storage_format must remain `parquet`",
                    contract.contract_id
                ),
            });
        }
        if contract.schema_version == 0 || contract.metadata_version == 0 {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` schema_version and metadata_version must be positive",
                    contract.contract_id
                ),
            });
        }
        if contract.object_ids.is_empty()
            || contract.key_columns.is_empty()
            || contract.required_consumers.is_empty()
            || contract.fields.is_empty()
            || contract.diagnostics.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` must keep object_ids, key_columns, required_consumers, fields, and diagnostics populated",
                    contract.contract_id
                ),
            });
        }
        if contract
            .object_ids
            .iter()
            .any(|object_id| object_id.trim().is_empty())
            || contract
                .key_columns
                .iter()
                .any(|column| column.trim().is_empty())
            || contract
                .required_consumers
                .iter()
                .any(|consumer| consumer.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` contains empty object_ids, key_columns, or required_consumers entries",
                    contract.contract_id
                ),
            });
        }
        for object_id in &contract.object_ids {
            if !warehouse_object_id_set.contains(object_id.as_str()) {
                return Err(GraphFrozenAssetError::Validation {
                    name: name.to_owned(),
                    reason: format!(
                        "contract `{}` object_id `{}` does not resolve to a frozen warehouse",
                        contract.contract_id, object_id
                    ),
                });
            }
        }
        let consumer_set: HashSet<&str> = contract
            .required_consumers
            .iter()
            .map(String::as_str)
            .collect();
        if !required_consumers.is_subset(&consumer_set) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` must include the unified visualization/report/database consumers",
                    contract.contract_id
                ),
            });
        }
        if contract.fields.iter().any(|field| {
            field.name.trim().is_empty()
                || field.kind.trim().is_empty()
                || field.encoding.trim().is_empty()
                || field.precision.trim().is_empty()
        }) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "contract `{}` contains incomplete field descriptors",
                    contract.contract_id
                ),
            });
        }
    }

    let mut uncovered = Vec::new();
    for object_id in &warehouse_object_ids {
        if !hala_graph_table_contract_ready_for_warehouse(object_id, &bundle.contracts)? {
            uncovered.push(object_id.clone());
        }
    }
    if !uncovered.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "contracts must cover every frozen warehouse with node/edge Parquet parity: {:?}",
                uncovered
            ),
        });
    }

    Ok(())
}

fn hala_graph_validate_frozen_acceptance_manifest(
    name: &str,
    manifest: &GraphAcceptanceManifestAsset,
) -> Result<(), GraphFrozenAssetError> {
    if manifest.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, manifest.version_tag
            ),
        });
    }
    if manifest.stage != HALA_GRAPH_FOUNDATION_STAGE {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "stage must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_STAGE, manifest.stage
            ),
        });
    }
    if manifest.manifest_id != HALA_GRAPH_ACCEPTANCE_MANIFEST_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "manifest_id must be `{}`, got `{}`",
                HALA_GRAPH_ACCEPTANCE_MANIFEST_ID, manifest.manifest_id
            ),
        });
    }
    if manifest.deliverable_id != "graph_acceptance_manifest" {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "deliverable_id must be `graph_acceptance_manifest`, got `{}`",
                manifest.deliverable_id
            ),
        });
    }
    if manifest.dimensions.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "dimensions must not be empty".to_owned(),
        });
    }
    if manifest.thresholds.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "thresholds must not be empty".to_owned(),
        });
    }
    if manifest.cases.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "cases must not be empty".to_owned(),
        });
    }
    if manifest.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }
    if manifest
        .dimensions
        .iter()
        .any(|dimension| dimension.trim().is_empty())
        || manifest
            .thresholds
            .keys()
            .any(|threshold| threshold.trim().is_empty())
    {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "dimensions and threshold keys must not contain empty entries".to_owned(),
        });
    }

    let mut case_ids = HashSet::new();
    let mut asset_paths = HashSet::new();
    for case in &manifest.cases {
        if case.case_id.trim().is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "case_id must not be empty".to_owned(),
            });
        }
        if !case_ids.insert(case.case_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("case_id `{}` must be unique", case.case_id),
            });
        }
        if !asset_paths.insert(case.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_path `{}` must be unique across acceptance cases",
                    case.asset_path
                ),
            });
        }
        if case.stage != HALA_GRAPH_FOUNDATION_STAGE {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "case `{}` stage must be `{}`, got `{}`",
                    case.case_id, HALA_GRAPH_FOUNDATION_STAGE, case.stage
                ),
            });
        }
        if case.scenario.trim().is_empty() || case.asset_path.trim().is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "case `{}` must keep scenario and asset_path populated",
                    case.case_id
                ),
            });
        }
        if case.required_objects.is_empty()
            || case.workflow_lanes.is_empty()
            || case.thresholds.is_empty()
            || case.evidence.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "case `{}` must keep required_objects, workflow_lanes, thresholds, and evidence populated",
                    case.case_id
                ),
            });
        }
        if !case.public {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("case `{}` must remain public", case.case_id),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&case.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "case `{}` asset_path `{}` is not registered as a frozen graph asset",
                    case.case_id, case.asset_path
                ),
            });
        }
        if case
            .required_objects
            .iter()
            .any(|object_id| object_id.trim().is_empty())
            || case
                .workflow_lanes
                .iter()
                .any(|lane| lane.trim().is_empty())
            || case
                .thresholds
                .keys()
                .any(|threshold| threshold.trim().is_empty())
            || case
                .evidence
                .iter()
                .any(|evidence| evidence.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "case `{}` contains empty required-object, workflow, threshold, or evidence entries",
                    case.case_id
                ),
            });
        }
    }

    Ok(())
}

fn hala_graph_validate_frozen_public_sample_bundle(
    name: &str,
    bundle: &GraphPublicSampleBundleAsset,
) -> Result<(), GraphFrozenAssetError> {
    if bundle.version_tag != HALA_GRAPH_FOUNDATION_VERSION {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "version_tag must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_VERSION, bundle.version_tag
            ),
        });
    }
    if bundle.stage != HALA_GRAPH_FOUNDATION_STAGE {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "stage must be `{}`, got `{}`",
                HALA_GRAPH_FOUNDATION_STAGE, bundle.stage
            ),
        });
    }
    if bundle.bundle_id != HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "bundle_id must be `{}`, got `{}`",
                HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID, bundle.bundle_id
            ),
        });
    }
    if bundle.deliverable_id != "graph_public_sample_bundle" {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: format!(
                "deliverable_id must be `graph_public_sample_bundle`, got `{}`",
                bundle.deliverable_id
            ),
        });
    }
    if bundle.integration_targets.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "integration_targets must not be empty".to_owned(),
        });
    }
    if bundle.samples.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "samples must not be empty".to_owned(),
        });
    }
    if bundle.diagnostics.is_empty() {
        return Err(GraphFrozenAssetError::Validation {
            name: name.to_owned(),
            reason: "diagnostics must not be empty".to_owned(),
        });
    }

    let mut sample_ids = HashSet::new();
    let mut asset_paths = HashSet::new();
    for sample in &bundle.samples {
        if sample.sample_id.trim().is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: "sample_id must not be empty".to_owned(),
            });
        }
        if !sample_ids.insert(sample.sample_id.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("sample_id `{}` must be unique", sample.sample_id),
            });
        }
        if !asset_paths.insert(sample.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "asset_path `{}` must be unique across public samples",
                    sample.asset_path
                ),
            });
        }
        if sample.display_name.trim().is_empty()
            || sample.asset_path.trim().is_empty()
            || sample.scenario.trim().is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "sample `{}` must keep display, asset path, and scenario fields populated",
                    sample.sample_id
                ),
            });
        }
        if sample.workflow_lanes.is_empty()
            || sample.object_ids.is_empty()
            || sample.package_kinds.is_empty()
            || sample.integration_targets.is_empty()
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "sample `{}` must keep workflow lanes, object ids, package kinds, and integration targets populated",
                    sample.sample_id
                ),
            });
        }
        if sample.diagnostics.is_empty() {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "sample `{}` diagnostics must not be empty",
                    sample.sample_id
                ),
            });
        }
        if !sample.public {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!("sample `{}` must remain public", sample.sample_id),
            });
        }
        if !HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&sample.asset_path.as_str()) {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "sample `{}` asset_path `{}` is not registered as a frozen graph asset",
                    sample.sample_id, sample.asset_path
                ),
            });
        }
        if sample
            .workflow_lanes
            .iter()
            .any(|lane| lane.trim().is_empty())
            || sample
                .object_ids
                .iter()
                .any(|object_id| object_id.trim().is_empty())
            || sample
                .package_kinds
                .iter()
                .any(|kind| kind.trim().is_empty())
            || sample
                .integration_targets
                .iter()
                .any(|target| target.trim().is_empty())
        {
            return Err(GraphFrozenAssetError::Validation {
                name: name.to_owned(),
                reason: format!(
                    "sample `{}` contains empty workflow, object, package, or integration entries",
                    sample.sample_id
                ),
            });
        }
    }

    Ok(())
}

pub fn hala_graph_frozen_warehouse(
    name: &str,
) -> Result<GraphWarehouseAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let registry_path = hala_graph_frozen_asset_path(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_WAREHOUSE_NAMES.contains(&name)
        || actual_kind != HALA_GRAPH_WAREHOUSE_OBJECT_KIND
    {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_WAREHOUSE_OBJECT_KIND,
            actual: actual_kind,
        });
    }

    let warehouse: GraphWarehouseAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_warehouse(name, registry_path, &warehouse)?;

    Ok(warehouse)
}

pub fn hala_graph_frozen_dynamic_replay(
    name: &str,
) -> Result<GraphDynamicReplayAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let registry_path = hala_graph_frozen_asset_path(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_DYNAMIC_REPLAY_NAMES.contains(&name)
        || actual_kind != HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND
    {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND,
            actual: actual_kind,
        });
    }

    let replay: GraphDynamicReplayAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_dynamic_replay(name, registry_path, &replay)?;

    Ok(replay)
}

pub fn hala_graph_frozen_path_task(
    name: &str,
) -> Result<GraphPathAnalysisTaskAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let registry_path = hala_graph_frozen_asset_path(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_PATH_TASK_NAMES.contains(&name)
        || actual_kind != HALA_GRAPH_PATH_TASK_OBJECT_KIND
    {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_PATH_TASK_OBJECT_KIND,
            actual: actual_kind,
        });
    }

    let path_task: GraphPathAnalysisTaskAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_path_task(name, registry_path, &path_task)?;

    Ok(path_task)
}

pub fn hala_graph_frozen_flow_benchmark(
    name: &str,
) -> Result<GraphFlowBenchmarkAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let registry_path = hala_graph_frozen_asset_path(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_FLOW_BENCHMARK_NAMES.contains(&name)
        || actual_kind != HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND
    {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND,
            actual: actual_kind,
        });
    }

    let benchmark: GraphFlowBenchmarkAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_flow_benchmark(name, registry_path, &benchmark)?;

    Ok(benchmark)
}

pub fn hala_graph_frozen_community_report(
    name: &str,
) -> Result<GraphCommunityDiscoveryReportAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let registry_path = hala_graph_frozen_asset_path(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_COMMUNITY_REPORT_NAMES.contains(&name)
        || actual_kind != HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND
    {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND,
            actual: actual_kind,
        });
    }

    let report: GraphCommunityDiscoveryReportAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_community_report(name, registry_path, &report)?;

    Ok(report)
}

pub fn hala_graph_frozen_template_bundle(
    name: &str,
) -> Result<GraphTemplateBundleAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_TEMPLATE_BUNDLE_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_TEMPLATE_BUNDLE_ID,
            actual: actual_kind,
        });
    }

    let bundle: GraphTemplateBundleAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_template_bundle(name, &bundle)?;

    Ok(bundle)
}

pub fn hala_graph_frozen_acceptance_manifest(
    name: &str,
) -> Result<GraphAcceptanceManifestAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_ACCEPTANCE_MANIFEST_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_ACCEPTANCE_MANIFEST_ID,
            actual: actual_kind,
        });
    }

    let manifest: GraphAcceptanceManifestAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_acceptance_manifest(name, &manifest)?;

    Ok(manifest)
}

pub fn hala_graph_frozen_public_sample_bundle(
    name: &str,
) -> Result<GraphPublicSampleBundleAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_PUBLIC_SAMPLE_BUNDLE_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID,
            actual: actual_kind,
        });
    }

    let bundle: GraphPublicSampleBundleAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_public_sample_bundle(name, &bundle)?;

    Ok(bundle)
}

pub fn hala_graph_frozen_table_contract_bundle(
    name: &str,
) -> Result<GraphTableContractBundleAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_TABLE_CONTRACT_BUNDLE_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID,
            actual: actual_kind,
        });
    }

    let bundle: GraphTableContractBundleAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_table_contract_bundle(name, &bundle)?;

    Ok(bundle)
}

pub fn hala_graph_frozen_hardware_plan_bundle(
    name: &str,
) -> Result<GraphHardwarePlanBundleAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_HARDWARE_PLAN_BUNDLE_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID,
            actual: actual_kind,
        });
    }

    let bundle: GraphHardwarePlanBundleAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_hardware_plan_bundle(name, &bundle)?;

    Ok(bundle)
}

pub fn hala_graph_frozen_foundation_packet(
    name: &str,
) -> Result<GraphFoundationPacketAsset, GraphFrozenAssetError> {
    let asset_json = hala_graph_frozen_asset(name)
        .ok_or_else(|| GraphFrozenAssetError::NotFound(name.to_owned()))?;
    let actual_kind = hala_graph_frozen_asset_type(name, asset_json)?;

    if !HALA_GRAPH_FROZEN_FOUNDATION_PACKET_NAMES.contains(&name) {
        return Err(GraphFrozenAssetError::TypeMismatch {
            name: name.to_owned(),
            expected: HALA_GRAPH_FOUNDATION_PACKET_WORKSPACE_KIND,
            actual: actual_kind,
        });
    }

    let packet: GraphFoundationPacketAsset =
        serde_json::from_str(asset_json).map_err(|source| GraphFrozenAssetError::Deserialize {
            name: name.to_owned(),
            source,
        })?;

    hala_graph_validate_frozen_foundation_packet(name, &packet)?;

    Ok(packet)
}

pub fn hala_graph_template_assets() -> Result<Vec<GraphTemplateAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_template_bundle("template_bundle")?.templates)
}

pub fn hala_graph_template_asset(
    template_id: &str,
) -> Result<GraphTemplateAsset, GraphFrozenAssetError> {
    hala_graph_template_assets()?
        .into_iter()
        .find(|template| template.template_id == template_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "template_bundle".to_owned(),
            reason: format!("unknown graph template asset `{}`", template_id),
        })
}

fn hala_graph_template_asset_record(template: GraphTemplateAsset) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_template_asset",
        HALA_GRAPH_FOUNDATION_VERSION,
        template,
    )
}

pub fn hala_graph_template_asset_workspace_record(
    template_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_template_asset_record(hala_graph_template_asset(
        template_id,
    )?))
}

pub fn hala_graph_template_asset_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_template_assets()?
        .into_iter()
        .map(hala_graph_template_asset_record)
        .collect())
}

pub fn hala_graph_capability_contracts(
) -> Result<Vec<GraphCapabilityContract>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.capability_contracts)
}

pub fn hala_graph_capability_commitments(
) -> Result<Vec<GraphCapabilityCommitment>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.capability_commitments)
}

pub fn hala_graph_workflows_served() -> Result<Vec<GraphWorkflowLaneAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.workflows_served)
}

pub fn hala_graph_stage_deliverables() -> Result<Vec<GraphStageDeliverable>, GraphFrozenAssetError>
{
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.stage_deliverables)
}

pub fn hala_graph_stage_checklist() -> Result<Vec<GraphStageChecklistAsset>, GraphFrozenAssetError>
{
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.stage_checklist)
}

pub fn hala_graph_bridge_plans() -> Result<Vec<GraphBridgePlan>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.bridge_plans)
}

pub fn hala_graph_promotion_rules() -> Result<Vec<GraphPromotionRule>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.promotion_rules)
}

pub fn hala_graph_workspace_routes() -> Result<Vec<GraphWorkspaceRoute>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.route_contracts)
}

pub fn hala_graph_workspace_route(
    route_id: &str,
) -> Result<GraphWorkspaceRoute, GraphFrozenAssetError> {
    hala_graph_workspace_routes()?
        .into_iter()
        .find(|route| route.route_id == route_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!("unknown graph workspace route `{}`", route_id),
        })
}

pub fn hala_graph_workspace_routes_for_target(
    target: &str,
) -> Result<Vec<GraphWorkspaceRoute>, GraphFrozenAssetError> {
    Ok(hala_graph_workspace_routes()?
        .into_iter()
        .filter(|route| route.target == target)
        .collect())
}

pub fn hala_graph_workspace_routes_for_object(
    object_id: &str,
) -> Result<Vec<GraphWorkspaceRoute>, GraphFrozenAssetError> {
    Ok(hala_graph_workspace_routes()?
        .into_iter()
        .filter(|route| {
            route
                .required_objects
                .iter()
                .any(|candidate| candidate == object_id)
        })
        .collect())
}

pub fn hala_graph_workspace_routes_for_workflow(
    workflow_lane: &str,
) -> Result<Vec<GraphWorkspaceRoute>, GraphFrozenAssetError> {
    Ok(hala_graph_workspace_routes()?
        .into_iter()
        .filter(|route| {
            route
                .workflow_lanes
                .iter()
                .any(|candidate| candidate == workflow_lane)
        })
        .collect())
}

pub fn hala_graph_formal_asset_return_paths(
) -> Result<Vec<GraphFormalAssetReturnPath>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.formal_asset_return_paths)
}

pub fn hala_graph_formal_asset_return_path(
    return_id: &str,
) -> Result<GraphFormalAssetReturnPath, GraphFrozenAssetError> {
    hala_graph_formal_asset_return_paths()?
        .into_iter()
        .find(|path| path.return_id == return_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!("unknown graph formal asset return path `{}`", return_id),
        })
}

pub fn hala_graph_formal_asset_return_path_for_target_object(
    target_object_id: &str,
) -> Result<GraphFormalAssetReturnPath, GraphFrozenAssetError> {
    let mut matches = hala_graph_formal_asset_return_paths()?
        .into_iter()
        .filter(|path| path.target_object_id == target_object_id);
    match (matches.next(), matches.next()) {
        (Some(path), None) => Ok(path),
        (None, _) => Err(GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!(
                "unknown graph formal asset return target object `{}`",
                target_object_id
            ),
        }),
        (Some(_), Some(_)) => Err(GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!(
                "graph formal asset return target object `{}` is not unique",
                target_object_id
            ),
        }),
    }
}

pub fn hala_graph_formal_asset_return_paths_for_source_object(
    source_object_id: &str,
) -> Result<Vec<GraphFormalAssetReturnPath>, GraphFrozenAssetError> {
    Ok(hala_graph_formal_asset_return_paths()?
        .into_iter()
        .filter(|path| path.source_object_id == source_object_id)
        .collect())
}

pub fn hala_graph_formal_asset_return_paths_for_workflow(
    workflow_lane: &str,
) -> Result<Vec<GraphFormalAssetReturnPath>, GraphFrozenAssetError> {
    Ok(hala_graph_formal_asset_return_paths()?
        .into_iter()
        .filter(|path| path.workflow_lane == workflow_lane)
        .collect())
}

pub fn hala_graph_module_relationships(
) -> Result<HashMap<String, GraphModuleRelationship>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.module_relationships)
}

pub fn hala_graph_shared_foundation_alignment(
) -> Result<GraphSharedFoundationAlignment, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.shared_foundation_alignment)
}

pub fn hala_graph_external_bridge_policy(
) -> Result<GraphExternalBridgePolicy, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.external_bridge_policy)
}

pub fn hala_graph_formal_objects() -> Result<Vec<GraphFormalObjectDescriptor>, GraphFrozenAssetError>
{
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?.formal_objects)
}

pub fn hala_graph_formal_object(
    object_id: &str,
) -> Result<GraphFormalObjectDescriptor, GraphFrozenAssetError> {
    hala_graph_formal_objects()?
        .into_iter()
        .find(|object| object.object_id == object_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!("unknown graph formal object `{}`", object_id),
        })
}

pub fn hala_graph_table_contract_bundle(
) -> Result<GraphTableContractBundleAsset, GraphFrozenAssetError> {
    hala_graph_frozen_table_contract_bundle("table_contracts")
}

pub fn hala_graph_table_contracts() -> Result<Vec<GraphTableContractAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_table_contract_bundle()?.contracts)
}

pub fn hala_graph_table_contract(
    contract_id: &str,
) -> Result<GraphTableContractAsset, GraphFrozenAssetError> {
    hala_graph_table_contracts()?
        .into_iter()
        .find(|contract| contract.contract_id == contract_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "table_contracts".to_owned(),
            reason: format!("unknown graph table contract `{}`", contract_id),
        })
}

fn hala_graph_table_contract_record(contract: GraphTableContractAsset) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_table_contract",
        HALA_GRAPH_FOUNDATION_VERSION,
        contract,
    )
}

pub fn hala_graph_table_contract_workspace_record(
    contract_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_table_contract_record(hala_graph_table_contract(
        contract_id,
    )?))
}

pub fn hala_graph_table_contract_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_table_contracts()?
        .into_iter()
        .map(hala_graph_table_contract_record)
        .collect())
}

pub fn hala_graph_table_contracts_for_warehouse(
    object_id: &str,
) -> Result<Vec<GraphTableContractAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_table_contracts()?
        .into_iter()
        .filter(|contract| {
            contract
                .object_ids
                .iter()
                .any(|candidate| candidate == object_id)
        })
        .collect())
}

pub fn hala_graph_table_contracts_ready_for_warehouse(
    object_id: &str,
) -> Result<bool, GraphFrozenAssetError> {
    let contracts = hala_graph_table_contracts()?;
    hala_graph_table_contract_ready_for_warehouse(object_id, &contracts)
}

pub fn hala_graph_hardware_plan_bundle(
) -> Result<GraphHardwarePlanBundleAsset, GraphFrozenAssetError> {
    hala_graph_frozen_hardware_plan_bundle("hardware_plans")
}

pub fn hala_graph_hardware_plans() -> Result<Vec<GraphHardwarePlanAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_hardware_plan_bundle()?.plans)
}

pub fn hala_graph_hardware_plan(
    lane_id: &str,
) -> Result<GraphHardwarePlanAsset, GraphFrozenAssetError> {
    hala_graph_hardware_plans()?
        .into_iter()
        .find(|plan| plan.lane_id == lane_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "hardware_plans".to_owned(),
            reason: format!("unknown graph hardware evaluation lane `{}`", lane_id),
        })
}

fn hala_graph_hardware_plan_record(plan: GraphHardwarePlanAsset) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record("graph_hardware_plan", HALA_GRAPH_FOUNDATION_VERSION, plan)
}

pub fn hala_graph_hardware_plan_workspace_record(
    lane_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_hardware_plan_record(hala_graph_hardware_plan(
        lane_id,
    )?))
}

pub fn hala_graph_hardware_plan_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_hardware_plans()?
        .into_iter()
        .map(hala_graph_hardware_plan_record)
        .collect())
}

pub fn hala_graph_public_sample_bundle(
) -> Result<GraphPublicSampleBundleAsset, GraphFrozenAssetError> {
    hala_graph_frozen_public_sample_bundle("public_samples")
}

pub fn hala_graph_public_sample_packages(
) -> Result<Vec<GraphPublicSamplePackageAsset>, GraphFrozenAssetError> {
    Ok(hala_graph_public_sample_bundle()?.samples)
}

pub fn hala_graph_public_sample_package(
    sample_id: &str,
) -> Result<GraphPublicSamplePackageAsset, GraphFrozenAssetError> {
    hala_graph_public_sample_packages()?
        .into_iter()
        .find(|sample| sample.sample_id == sample_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "public_samples".to_owned(),
            reason: format!("unknown public graph sample package `{}`", sample_id),
        })
}

fn hala_graph_public_sample_package_record(
    sample: GraphPublicSamplePackageAsset,
) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_public_sample_package",
        HALA_GRAPH_FOUNDATION_VERSION,
        sample,
    )
}

pub fn hala_graph_public_sample_package_workspace_record(
    sample_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_public_sample_package_record(
        hala_graph_public_sample_package(sample_id)?,
    ))
}

pub fn hala_graph_public_sample_package_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_public_sample_packages()?
        .into_iter()
        .map(hala_graph_public_sample_package_record)
        .collect())
}

fn hala_graph_workspace_route_record(route: GraphWorkspaceRoute) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_workspace_route",
        HALA_GRAPH_FOUNDATION_VERSION,
        route,
    )
}

pub fn hala_graph_workspace_route_workspace_record(
    route_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_workspace_route_record(
        hala_graph_workspace_route(route_id)?,
    ))
}

pub fn hala_graph_workspace_route_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_workspace_routes()?
        .into_iter()
        .filter(|route| route.public)
        .map(hala_graph_workspace_route_record)
        .collect())
}

fn hala_graph_formal_asset_return_path_record(
    path: GraphFormalAssetReturnPath,
) -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_formal_asset_return_path",
        HALA_GRAPH_FOUNDATION_VERSION,
        path,
    )
}

pub fn hala_graph_formal_asset_return_path_workspace_record(
    return_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_formal_asset_return_path_record(
        hala_graph_formal_asset_return_path(return_id)?,
    ))
}

pub fn hala_graph_formal_asset_return_path_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    Ok(hala_graph_formal_asset_return_paths()?
        .into_iter()
        .map(hala_graph_formal_asset_return_path_record)
        .collect())
}

pub fn hala_graph_public_sample_assets() -> Result<Vec<GraphAssetIndexEntry>, GraphFrozenAssetError>
{
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?
        .asset_index
        .into_iter()
        .filter(|entry| entry.public)
        .collect())
}

pub fn hala_graph_internal_validation_assets(
) -> Result<Vec<GraphAssetIndexEntry>, GraphFrozenAssetError> {
    Ok(hala_graph_frozen_foundation_packet("foundation_packet")?
        .asset_index
        .into_iter()
        .filter(|entry| !entry.public)
        .collect())
}

pub fn hala_graph_frozen_asset_payloads() -> Result<BTreeMap<String, Value>, GraphFrozenAssetError>
{
    let mut payloads = BTreeMap::new();
    for (&asset_name, &asset_path) in hala_graph_frozen_asset_names()
        .iter()
        .zip(hala_graph_frozen_asset_paths().iter())
    {
        payloads.insert(
            asset_path.to_owned(),
            hala_graph_frozen_asset_payload(asset_name)?,
        );
    }
    Ok(payloads)
}

pub fn hala_graph_load_archived_asset_payloads(
    root: impl AsRef<Path>,
) -> Result<BTreeMap<String, Value>, GraphFrozenAssetError> {
    let root = root.as_ref();
    let packet = hala_graph_frozen_foundation_packet("foundation_packet")?;
    let mut payloads = BTreeMap::new();

    for asset_path in packet.asset_paths {
        let target = root.join(&asset_path);
        let text = fs::read_to_string(&target).map_err(|source| GraphFrozenAssetError::Io {
            path: target.display().to_string(),
            source,
        })?;
        let payload =
            serde_json::from_str(&text).map_err(|source| GraphFrozenAssetError::Deserialize {
                name: asset_path.clone(),
                source,
            })?;
        payloads.insert(asset_path, payload);
    }

    Ok(payloads)
}

pub fn hala_graph_compare_assets(
    left: &BTreeMap<String, Value>,
    right: &BTreeMap<String, Value>,
) -> GraphAssetComparison {
    let left_names: BTreeSet<&str> = left.keys().map(String::as_str).collect();
    let right_names: BTreeSet<&str> = right.keys().map(String::as_str).collect();
    let mut changed = Vec::new();

    for asset in left_names.intersection(&right_names) {
        let left_payload = left.get(*asset).expect("left asset must exist");
        let right_payload = right.get(*asset).expect("right asset must exist");
        if left_payload != right_payload {
            changed.push(GraphAssetDelta {
                asset: (*asset).to_owned(),
                left_fingerprint: hala_graph_json_fingerprint(left_payload),
                right_fingerprint: hala_graph_json_fingerprint(right_payload),
            });
        }
    }

    GraphAssetComparison {
        added: right_names
            .difference(&left_names)
            .map(|asset| (*asset).to_owned())
            .collect(),
        removed: left_names
            .difference(&right_names)
            .map(|asset| (*asset).to_owned())
            .collect(),
        changed,
    }
}

pub fn hala_graph_archive_assets(
    root: impl AsRef<Path>,
) -> Result<BTreeMap<String, String>, GraphFrozenAssetError> {
    let root = root.as_ref();
    fs::create_dir_all(root).map_err(|source| GraphFrozenAssetError::Io {
        path: root.display().to_string(),
        source,
    })?;

    let packet = hala_graph_frozen_foundation_packet("foundation_packet")?;
    let mut archived = BTreeMap::new();
    for asset_path in packet.asset_paths {
        let asset_name = hala_graph_asset_name_for_path(&asset_path).ok_or_else(|| {
            GraphFrozenAssetError::Validation {
                name: "foundation_packet".to_owned(),
                reason: format!(
                    "asset path `{}` is not registered as a frozen graph asset",
                    asset_path
                ),
            }
        })?;
        let asset_text = hala_graph_frozen_asset(asset_name)
            .ok_or_else(|| GraphFrozenAssetError::NotFound(asset_name.to_owned()))?;
        let target = root.join(&asset_path);
        if let Some(parent) = target.parent() {
            fs::create_dir_all(parent).map_err(|source| GraphFrozenAssetError::Io {
                path: parent.display().to_string(),
                source,
            })?;
        }
        fs::write(&target, asset_text).map_err(|source| GraphFrozenAssetError::Io {
            path: target.display().to_string(),
            source,
        })?;
        archived.insert(asset_path, target.display().to_string());
    }
    Ok(archived)
}

pub fn hala_graph_public_sample_workspace_records(
    sample_id: &str,
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    let sample = hala_graph_public_sample_package(sample_id)?;

    let mut records = vec![hala_graph_public_sample_package_record(sample.clone())];
    let mut loaded_asset_paths = BTreeSet::new();

    for object_id in &sample.object_ids {
        let entry = hala_graph_asset_index_by_object_id(object_id)?.ok_or_else(|| {
            GraphFrozenAssetError::Validation {
                name: "foundation_packet".to_owned(),
                reason: format!(
                    "public sample `{}` object `{}` does not resolve through asset_index",
                    sample_id, object_id
                ),
            }
        })?;
        if !sample.package_kinds.contains(&entry.artifact_kind) {
            return Err(GraphFrozenAssetError::Validation {
                name: "public_samples".to_owned(),
                reason: format!(
                    "sample `{}` does not declare asset kind `{}` for object `{}`",
                    sample_id, entry.artifact_kind, object_id
                ),
            });
        }
        loaded_asset_paths.insert(entry.asset_path.clone());
        records.push(hala_graph_workspace_record_for_asset_path(
            &entry.asset_path,
        )?);
    }

    if !loaded_asset_paths.contains(sample.asset_path.as_str()) {
        return Err(GraphFrozenAssetError::Validation {
            name: "public_samples".to_owned(),
            reason: format!(
                "sample `{}` primary asset path `{}` does not map to its declared object chain",
                sample_id, sample.asset_path
            ),
        });
    }

    Ok(records)
}

pub fn hala_graph_foundation_readiness_workspace_record() -> GraphWorkspaceRecord {
    hala_graph_report_workspace_record(
        "graph_freeze_readiness_report",
        HALA_GRAPH_FOUNDATION_VERSION,
        hala_graph_foundation_readiness_report(),
    )
}

pub fn hala_graph_first_usable_readiness_workspace_record(
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_report_workspace_record(
        "graph_first_usable_readiness_report",
        HALA_GRAPH_FOUNDATION_VERSION,
        hala_graph_first_usable_readiness_report()?,
    ))
}

pub fn hala_graph_first_usable_promotion_gate(
    capability_id: &str,
) -> Result<GraphFirstUsablePromotionGate, GraphFrozenAssetError> {
    hala_graph_first_usable_promotion_gates()?
        .into_iter()
        .find(|gate| gate.capability_id == capability_id)
        .ok_or_else(|| GraphFrozenAssetError::Validation {
            name: "foundation_packet".to_owned(),
            reason: format!(
                "unknown first usable graph promotion gate `{}`",
                capability_id
            ),
        })
}

pub fn hala_graph_first_usable_promotion_gate_workspace_record(
    capability_id: &str,
) -> Result<GraphWorkspaceRecord, GraphFrozenAssetError> {
    Ok(hala_graph_report_workspace_record(
        "graph_first_usable_promotion_gate",
        HALA_GRAPH_FOUNDATION_VERSION,
        hala_graph_first_usable_promotion_gate(capability_id)?,
    ))
}

pub fn hala_graph_first_usable_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    let promotion_gate_ids: Vec<String> = hala_graph_first_usable_promotion_gates()?
        .into_iter()
        .map(|gate| gate.capability_id)
        .collect();
    let mut records = vec![
        hala_graph_foundation_readiness_workspace_record(),
        hala_graph_first_usable_readiness_workspace_record()?,
    ];
    for capability_id in promotion_gate_ids {
        records.push(hala_graph_first_usable_promotion_gate_workspace_record(
            &capability_id,
        )?);
    }

    Ok(records)
}

pub fn hala_graph_builtin_workspace_records(
) -> Result<Vec<GraphWorkspaceRecord>, GraphFrozenAssetError> {
    let mut records: Vec<GraphWorkspaceRecord> = hala_graph_frozen_asset_names()
        .iter()
        .map(|asset_name| hala_graph_workspace_record_for_asset_name(*asset_name))
        .collect::<Result<_, _>>()?;
    records.extend(hala_graph_table_contract_workspace_records()?);
    records.extend(hala_graph_public_sample_package_workspace_records()?);
    records.extend(hala_graph_hardware_plan_workspace_records()?);
    records.extend(hala_graph_workspace_route_workspace_records()?);
    records.extend(hala_graph_formal_asset_return_path_workspace_records()?);
    records.extend(hala_graph_first_usable_workspace_records()?);
    Ok(records)
}

pub fn hala_graph_public_capabilities() -> &'static [&'static str] {
    &HALA_GRAPH_PUBLIC_CAPABILITIES
}

pub fn hala_graph_internal_validation_capabilities() -> &'static [&'static str] {
    &HALA_GRAPH_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn hala_graph_pending_first_usable_promotions() -> &'static [&'static str] {
    &HALA_GRAPH_PENDING_FIRST_USABLE_PROMOTION_IDS
}

fn hala_graph_json_contains_all(haystack: &str, needles: &[&str]) -> bool {
    needles.iter().all(|needle| haystack.contains(needle))
}

pub fn hala_graph_foundation_readiness_report() -> GraphFoundationReadinessReport {
    let foundation_packet_ready = hala_graph_json_contains_all(
        HALA_GRAPH_FOUNDATION_JSON,
        &[
            HALA_GRAPH_FOUNDATION_PACKET_ID,
            HALA_GRAPH_FOUNDATION_STAGE,
            HALA_GRAPH_FOUNDATION_VERSION,
            "\"stage_checklist\"",
            "\"formal_asset_return_paths\"",
        ],
    );
    let acceptance_manifest_ready = hala_graph_json_contains_all(
        HALA_GRAPH_ACCEPTANCE_MANIFEST_JSON,
        &[
            "graph_acceptance_manifest_v1",
            "knowledge_graph_warehouse_freeze_sample",
            "transport_replay_path_chain",
            "community_report_bridge_baseline",
        ],
    );
    let template_bundle_ready = hala_graph_json_contains_all(
        HALA_GRAPH_TEMPLATE_BUNDLE_JSON,
        &[
            "graph_template_bundle_v1",
            "knowledge_graph_template",
            "transport_replay_template",
            "community_report_template",
        ],
    );
    let public_sample_bundle_ready = hala_graph_json_contains_all(
        HALA_GRAPH_PUBLIC_SAMPLES_JSON,
        &[
            "graph_public_samples_v1",
            "knowledge_graph_public_sample",
            "transport_replay_chain_public_sample",
            "community_report_public_sample",
        ],
    );
    let table_contract_bundle_ready = hala_graph_json_contains_all(
        HALA_GRAPH_TABLE_CONTRACTS_JSON,
        &[
            "graph_table_contracts_v1",
            "knowledge_graph_node_table_parquet",
            "knowledge_graph_edge_table_parquet",
            "transport_graph_edge_table_parquet",
        ],
    );
    let hardware_plan_bundle_ready = hala_graph_json_contains_all(
        HALA_GRAPH_HARDWARE_PLANS_JSON,
        &[
            "graph_hardware_plans_v1",
            "avx2_graph_traversal_and_aggregation",
            "avx512_sparse_batch_processing",
            "gpu_pagerank_and_centrality",
        ],
    );
    let public_capabilities_ready =
        hala_graph_json_contains_all(HALA_GRAPH_FOUNDATION_JSON, &HALA_GRAPH_PUBLIC_CAPABILITIES);
    let internal_validation_capabilities_ready = hala_graph_json_contains_all(
        HALA_GRAPH_FOUNDATION_JSON,
        &HALA_GRAPH_INTERNAL_VALIDATION_CAPABILITIES,
    );
    let first_usable_promotion_ready = HALA_GRAPH_FOUNDATION_JSON
        .contains("first_usable_capability")
        && hala_graph_json_contains_all(
            HALA_GRAPH_FOUNDATION_JSON,
            &HALA_GRAPH_PENDING_FIRST_USABLE_PROMOTION_IDS,
        );
    let archive_asset_count = HALA_GRAPH_FROZEN_ASSET_NAMES.len();
    let passed = foundation_packet_ready
        && acceptance_manifest_ready
        && template_bundle_ready
        && public_sample_bundle_ready
        && table_contract_bundle_ready
        && hardware_plan_bundle_ready
        && public_capabilities_ready
        && internal_validation_capabilities_ready
        && first_usable_promotion_ready
        && archive_asset_count == 17;

    GraphFoundationReadinessReport {
        packet_id: HALA_GRAPH_FOUNDATION_PACKET_ID,
        current_stage: HALA_GRAPH_FOUNDATION_STAGE,
        version_tag: HALA_GRAPH_FOUNDATION_VERSION,
        foundation_packet_ready,
        acceptance_manifest_ready,
        template_bundle_ready,
        public_sample_bundle_ready,
        table_contract_bundle_ready,
        hardware_plan_bundle_ready,
        public_capabilities_ready,
        internal_validation_capabilities_ready,
        first_usable_promotion_ready,
        public_capability_count: HALA_GRAPH_PUBLIC_CAPABILITIES.len(),
        internal_validation_capability_count: HALA_GRAPH_INTERNAL_VALIDATION_CAPABILITIES.len(),
        pending_first_usable_promotion_count: HALA_GRAPH_PENDING_FIRST_USABLE_PROMOTION_IDS.len(),
        archive_asset_count,
        passed,
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
pub struct GraphWarehouseCompressionSnapshot {
    pub compression_ratio: f64,
    pub bytes_per_active_edge: f64,
}

#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
pub struct GraphWarehouseComparisonSnapshot {
    pub same_direction: bool,
    pub same_node_count: bool,
    pub same_edge_count: bool,
    pub weight_l1_delta: f64,
}

#[derive(Debug, Clone)]
struct GraphMutableReplayNode {
    active: bool,
    attributes: Map<String, Value>,
}

#[derive(Debug, Clone)]
struct GraphMutableReplayEdge {
    src: usize,
    dst: usize,
    weight: f64,
    active: bool,
    time_begin: i64,
    time_end: i64,
    attributes: Map<String, Value>,
}

fn hala_graph_active_node_count(warehouse: &GraphWarehouseAsset) -> usize {
    warehouse.nodes.iter().filter(|node| node.active).count()
}

fn hala_graph_active_edge_count(warehouse: &GraphWarehouseAsset) -> usize {
    warehouse.edges.iter().filter(|edge| edge.active).count()
}

fn hala_graph_edge_key(directed: bool, src: usize, dst: usize) -> (usize, usize) {
    if directed || src <= dst {
        (src, dst)
    } else {
        (dst, src)
    }
}

fn hala_graph_missing_delivery_categories(packet: &GraphFoundationPacketAsset) -> Vec<String> {
    let present: HashSet<&str> = packet
        .stage_deliverables
        .iter()
        .map(|item| item.category.as_str())
        .collect();

    HALA_GRAPH_REQUIRED_DELIVERY_CATEGORIES
        .iter()
        .filter(|category| !present.contains(**category))
        .map(|category| (*category).to_owned())
        .collect()
}

fn hala_graph_pending_promotion_ids(
    packet: &GraphFoundationPacketAsset,
    target_stage: &str,
) -> Vec<String> {
    packet
        .promotion_rules
        .iter()
        .filter(|rule| {
            rule.current_state == "frozen_semantics" && rule.target_stage == target_stage
        })
        .map(|rule| rule.capability_id.clone())
        .collect()
}

fn hala_graph_blocking_bridge_ids(packet: &GraphFoundationPacketAsset) -> Vec<String> {
    packet
        .bridge_plans
        .iter()
        .filter(|plan| plan.replacement_plan.is_empty() || plan.exit_condition.is_empty())
        .map(|plan| plan.bridge_id.clone())
        .collect()
}

fn hala_graph_metadata_field_completion(metadata: &GraphObjectMetadata) -> f64 {
    let required_fields = [
        metadata.schema_version > 0,
        !metadata.object_kind.is_empty(),
        !metadata.source_format.is_empty(),
        !metadata.object_id.is_empty(),
        !metadata.project_id.is_empty(),
        !metadata.workspace_id.is_empty(),
        !metadata.object_name.is_empty(),
        !metadata.stage.is_empty(),
        !metadata.scenario.is_empty(),
        !metadata.created_at.is_empty(),
        !metadata.updated_at.is_empty(),
        !metadata.producer.is_empty(),
    ];

    required_fields.iter().filter(|item| **item).count() as f64 / required_fields.len() as f64
}

fn hala_graph_thresholds_met(
    metrics: &BTreeMap<String, f64>,
    thresholds: &HashMap<String, f64>,
) -> bool {
    thresholds.iter().all(|(key, threshold)| {
        metrics.get(key).copied().unwrap_or(f64::NEG_INFINITY) + 1.0e-12 >= *threshold
    })
}

pub fn hala_graph_warehouse_compression_snapshot(
    warehouse: &GraphWarehouseAsset,
) -> Result<GraphWarehouseCompressionSnapshot, GraphFrozenAssetError> {
    let active_nodes: Vec<usize> = warehouse
        .nodes
        .iter()
        .filter(|node| node.active)
        .map(|node| node.node_id)
        .collect();
    let node_to_index: HashMap<usize, usize> = active_nodes
        .iter()
        .enumerate()
        .map(|(index, node_id)| (*node_id, index))
        .collect();
    let mut row_counts = vec![0usize; active_nodes.len()];
    let mut col_counts = vec![0usize; active_nodes.len()];

    for edge in warehouse.edges.iter().filter(|edge| edge.active) {
        let Some(&src_index) = node_to_index.get(&edge.src) else {
            return Err(GraphFrozenAssetError::Validation {
                name: warehouse.metadata.object_id.clone(),
                reason: format!(
                    "active edge `{} -> {}` references a missing active source node",
                    edge.src, edge.dst
                ),
            });
        };
        let Some(&dst_index) = node_to_index.get(&edge.dst) else {
            return Err(GraphFrozenAssetError::Validation {
                name: warehouse.metadata.object_id.clone(),
                reason: format!(
                    "active edge `{} -> {}` references a missing active destination node",
                    edge.src, edge.dst
                ),
            });
        };

        row_counts[src_index] += 1;
        col_counts[dst_index] += 1;
        if !warehouse.metadata.directed {
            row_counts[dst_index] += 1;
            col_counts[src_index] += 1;
        }
    }

    let slot_count = row_counts.iter().sum::<usize>();
    let storage_bytes = ((active_nodes.len() + 1) * 16 + slot_count * 32) as f64;
    let active_edge_count = hala_graph_active_edge_count(warehouse);
    let dense_bytes = (active_nodes.len() * active_nodes.len() * 8) as f64;

    Ok(GraphWarehouseCompressionSnapshot {
        compression_ratio: if storage_bytes > 0.0 {
            dense_bytes / storage_bytes
        } else {
            0.0
        },
        bytes_per_active_edge: if active_edge_count > 0 {
            storage_bytes / active_edge_count as f64
        } else {
            0.0
        },
    })
}

pub fn hala_graph_compare_warehouses(
    lhs: &GraphWarehouseAsset,
    rhs: &GraphWarehouseAsset,
) -> GraphWarehouseComparisonSnapshot {
    let mut lhs_edges: Vec<((usize, usize), f64)> = lhs
        .edges
        .iter()
        .filter(|edge| edge.active)
        .map(|edge| {
            (
                hala_graph_edge_key(lhs.metadata.directed, edge.src, edge.dst),
                edge.weight,
            )
        })
        .collect();
    let mut rhs_edges: Vec<((usize, usize), f64)> = rhs
        .edges
        .iter()
        .filter(|edge| edge.active)
        .map(|edge| {
            (
                hala_graph_edge_key(rhs.metadata.directed, edge.src, edge.dst),
                edge.weight,
            )
        })
        .collect();

    lhs_edges.sort_by(|(lhs_key, lhs_weight), (rhs_key, rhs_weight)| {
        lhs_key
            .cmp(rhs_key)
            .then_with(|| lhs_weight.total_cmp(rhs_weight))
    });
    rhs_edges.sort_by(|(lhs_key, lhs_weight), (rhs_key, rhs_weight)| {
        lhs_key
            .cmp(rhs_key)
            .then_with(|| lhs_weight.total_cmp(rhs_weight))
    });

    let mut lhs_index = 0usize;
    let mut rhs_index = 0usize;
    let mut weight_l1_delta = 0.0f64;

    while lhs_index < lhs_edges.len() && rhs_index < rhs_edges.len() {
        let (lhs_key, lhs_weight) = lhs_edges[lhs_index];
        let (rhs_key, rhs_weight) = rhs_edges[rhs_index];

        if lhs_key == rhs_key {
            weight_l1_delta += (lhs_weight - rhs_weight).abs();
            lhs_index += 1;
            rhs_index += 1;
        } else if lhs_key < rhs_key {
            weight_l1_delta += lhs_weight.abs();
            lhs_index += 1;
        } else {
            weight_l1_delta += rhs_weight.abs();
            rhs_index += 1;
        }
    }

    while lhs_index < lhs_edges.len() {
        weight_l1_delta += lhs_edges[lhs_index].1.abs();
        lhs_index += 1;
    }
    while rhs_index < rhs_edges.len() {
        weight_l1_delta += rhs_edges[rhs_index].1.abs();
        rhs_index += 1;
    }

    GraphWarehouseComparisonSnapshot {
        same_direction: lhs.metadata.directed == rhs.metadata.directed,
        same_node_count: lhs.nodes.len() == rhs.nodes.len(),
        same_edge_count: lhs_edges.len() == rhs_edges.len() && weight_l1_delta <= 1.0e-12,
        weight_l1_delta,
    }
}

fn hala_graph_apply_dynamic_replay(
    warehouse: &GraphWarehouseAsset,
    replay: &GraphDynamicReplayAsset,
) -> Result<GraphWarehouseAsset, GraphFrozenAssetError> {
    if warehouse.metadata.object_id != replay.base_object_id {
        return Err(GraphFrozenAssetError::Validation {
            name: replay.metadata.object_id.clone(),
            reason: format!(
                "replay expects base object `{}`, got `{}`",
                replay.base_object_id, warehouse.metadata.object_id
            ),
        });
    }

    let mut node_lookup: BTreeMap<usize, GraphMutableReplayNode> = warehouse
        .nodes
        .iter()
        .map(|node| {
            (
                node.node_id,
                GraphMutableReplayNode {
                    active: node.active,
                    attributes: node.attributes.clone(),
                },
            )
        })
        .collect();
    let mut edge_items: Vec<GraphMutableReplayEdge> = warehouse
        .edges
        .iter()
        .map(|edge| GraphMutableReplayEdge {
            src: edge.src,
            dst: edge.dst,
            weight: edge.weight,
            active: edge.active,
            time_begin: edge.time_begin,
            time_end: edge.time_end,
            attributes: edge.attributes.clone(),
        })
        .collect();
    let mut events: Vec<&GraphReplayEvent> = replay.events.iter().collect();
    events.sort_by_key(|event| event.timestamp_us);

    for event in events {
        let find_edge_index = |items: &[GraphMutableReplayEdge], src: usize, dst: usize| {
            let desired = hala_graph_edge_key(warehouse.metadata.directed, src, dst);
            items
                .iter()
                .enumerate()
                .rev()
                .find(|(_, item)| {
                    item.active
                        && hala_graph_edge_key(warehouse.metadata.directed, item.src, item.dst)
                            == desired
                })
                .map(|(index, _)| index)
        };

        match event.kind.as_str() {
            "add_edge" => {
                let (Some(src), Some(dst), Some(weight)) = (event.src, event.dst, event.weight)
                else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` is missing edge coordinates",
                            event.event_id
                        ),
                    });
                };
                edge_items.push(GraphMutableReplayEdge {
                    src,
                    dst,
                    weight,
                    active: true,
                    time_begin: event.timestamp_us,
                    time_end: event.timestamp_us,
                    attributes: event.attributes.clone(),
                });
            }
            "remove_edge" => {
                let (Some(src), Some(dst)) = (event.src, event.dst) else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` is missing edge coordinates",
                            event.event_id
                        ),
                    });
                };
                let Some(edge_index) = find_edge_index(&edge_items, src, dst) else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` cannot find edge to remove",
                            event.event_id
                        ),
                    });
                };
                edge_items[edge_index].active = false;
                edge_items[edge_index].time_end = event.timestamp_us;
            }
            "update_edge_weight" => {
                let (Some(src), Some(dst), Some(weight)) = (event.src, event.dst, event.weight)
                else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` is missing edge coordinates",
                            event.event_id
                        ),
                    });
                };
                let Some(edge_index) = find_edge_index(&edge_items, src, dst) else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` cannot find edge to update",
                            event.event_id
                        ),
                    });
                };
                edge_items[edge_index].weight = weight;
                edge_items[edge_index].time_end = event.timestamp_us;
            }
            "set_node_attr" => {
                let (Some(node_id), Some(field_name)) = (event.node, event.field_name.as_ref())
                else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` is missing node attribute target",
                            event.event_id
                        ),
                    });
                };
                let Some(node) = node_lookup.get_mut(&node_id) else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` cannot find node `{}`",
                            event.event_id, node_id
                        ),
                    });
                };
                node.attributes.insert(
                    field_name.clone(),
                    event.value.clone().unwrap_or(Value::Null),
                );
            }
            "set_edge_attr" => {
                let (Some(src), Some(dst), Some(field_name)) =
                    (event.src, event.dst, event.field_name.as_ref())
                else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` is missing edge attribute target",
                            event.event_id
                        ),
                    });
                };
                let Some(edge_index) = find_edge_index(&edge_items, src, dst) else {
                    return Err(GraphFrozenAssetError::Validation {
                        name: replay.metadata.object_id.clone(),
                        reason: format!(
                            "replay event `{}` cannot find edge attribute target",
                            event.event_id
                        ),
                    });
                };
                edge_items[edge_index].attributes.insert(
                    field_name.clone(),
                    event.value.clone().unwrap_or(Value::Null),
                );
                edge_items[edge_index].time_end = event.timestamp_us;
            }
            other => {
                return Err(GraphFrozenAssetError::Validation {
                    name: replay.metadata.object_id.clone(),
                    reason: format!("unsupported replay event kind `{}`", other),
                });
            }
        }
    }

    let mut diagnostics = warehouse.diagnostics.clone();
    diagnostics.extend(replay.diagnostics.clone());
    diagnostics.push(GraphDiagnosticRecord {
        code: "HALA_GRAPH_REPLAY_APPLIED".to_owned(),
        severity: "info".to_owned(),
        message: "dynamic replay was applied to a frozen warehouse".to_owned(),
        context: serde_json::json!({
            "replay_object_id": replay.metadata.object_id,
            "base_object_id": warehouse.metadata.object_id,
            "result_object_id": replay.result_metadata.object_id,
        })
        .as_object()
        .cloned()
        .unwrap_or_default(),
    });

    let mut version_trace = warehouse.version_trace.clone();
    version_trace.extend(replay.version_trace.clone());
    version_trace.push(GraphVersionTraceStep {
        step_index: warehouse.version_trace.len() + replay.version_trace.len(),
        stage: "replay_applied".to_owned(),
        input_object_id: warehouse.metadata.object_id.clone(),
        output_object_id: replay.result_metadata.object_id.clone(),
        note: "dynamic replay events were applied to the base warehouse".to_owned(),
    });

    Ok(GraphWarehouseAsset {
        version_tag: replay.version_tag.clone(),
        metadata: replay.result_metadata.clone(),
        workspace_object_kind: warehouse.workspace_object_kind.clone(),
        formal_asset_path: format!("generated://{}", replay.result_metadata.object_id),
        compare_group: replay.result_compare_group.clone(),
        integration_targets: warehouse.integration_targets.clone(),
        acceptance_case_ids: replay.result_acceptance_case_ids.clone(),
        exportable_formats: warehouse.exportable_formats.clone(),
        node_fields: warehouse.node_fields.clone(),
        edge_fields: warehouse.edge_fields.clone(),
        nodes: node_lookup
            .into_iter()
            .map(|(node_id, value)| GraphWarehouseNode {
                node_id,
                active: value.active,
                attributes: value.attributes,
            })
            .collect(),
        edges: edge_items
            .into_iter()
            .map(|item| GraphWarehouseEdge {
                src: item.src,
                dst: item.dst,
                weight: item.weight,
                active: item.active,
                time_begin: item.time_begin,
                time_end: item.time_end,
                attributes: item.attributes,
            })
            .collect(),
        diagnostics,
        version_trace,
    })
}

pub fn hala_graph_materialize_dynamic_replay(
    warehouse: &GraphWarehouseAsset,
    replay: &GraphDynamicReplayAsset,
) -> Result<GraphWarehouseAsset, GraphFrozenAssetError> {
    hala_graph_apply_dynamic_replay(warehouse, replay)
}

fn hala_graph_path_nodes(
    path_task: &GraphPathAnalysisTaskAsset,
) -> Result<Vec<usize>, GraphFrozenAssetError> {
    if !path_task
        .parent_by_node
        .contains_key(&path_task.target_node)
        && !path_task
            .distance_by_node
            .contains_key(&path_task.target_node)
    {
        return Ok(Vec::new());
    }

    let mut path = vec![path_task.target_node];
    let mut current = path_task.target_node;
    let mut seen = HashSet::from([current]);

    loop {
        let Some(parent) = path_task.parent_by_node.get(&current) else {
            break;
        };
        let Some(parent) = *parent else {
            break;
        };
        if !seen.insert(parent) {
            return Err(GraphFrozenAssetError::Validation {
                name: path_task.metadata.object_id.clone(),
                reason: "path task parent chain contains a cycle".to_owned(),
            });
        }
        path.push(parent);
        current = parent;
    }

    path.reverse();
    Ok(path)
}

fn hala_graph_exportable_format_ready(warehouse: &GraphWarehouseAsset, format: &str) -> bool {
    warehouse
        .exportable_formats
        .iter()
        .any(|candidate| candidate == format)
}

fn hala_graph_xml_escape(value: &str) -> String {
    value
        .replace('&', "&amp;")
        .replace('<', "&lt;")
        .replace('>', "&gt;")
        .replace('"', "&quot;")
        .replace('\'', "&apos;")
}

fn hala_graph_format_number(value: f64) -> String {
    if !value.is_finite() {
        return value.to_string();
    }
    if value.fract().abs() <= 1.0e-12 {
        return (value as i64).to_string();
    }

    let mut formatted = format!("{:.17}", value);
    while formatted.contains('.') && formatted.ends_with('0') {
        formatted.pop();
    }
    if formatted.ends_with('.') {
        formatted.pop();
    }
    formatted
}

fn hala_graph_format_json_value(value: &Value) -> String {
    match value {
        Value::Bool(flag) => {
            if *flag {
                "true".to_owned()
            } else {
                "false".to_owned()
            }
        }
        Value::Number(number) => number.to_string(),
        Value::String(text) => text.clone(),
        Value::Null => String::new(),
        other => other.to_string(),
    }
}

fn hala_graph_graphml_type(kind: &str) -> &'static str {
    match kind {
        "float64" => "double",
        "int64" => "long",
        "bool" => "boolean",
        "text_utf8" => "string",
        _ => "string",
    }
}

pub fn hala_graph_graphml_payload(warehouse: &GraphWarehouseAsset) -> String {
    let include_weight_field = warehouse
        .edge_fields
        .iter()
        .all(|field| field.name != "weight");
    let mut lines = vec![
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>".to_owned(),
        "<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">".to_owned(),
    ];

    for (index, field) in warehouse.node_fields.iter().enumerate() {
        lines.push(format!(
            "  <key id=\"n{}\" for=\"node\" attr.name=\"{}\" attr.type=\"{}\"/>",
            index,
            hala_graph_xml_escape(&field.name),
            hala_graph_graphml_type(&field.kind)
        ));
    }
    for (index, field) in warehouse.edge_fields.iter().enumerate() {
        lines.push(format!(
            "  <key id=\"e{}\" for=\"edge\" attr.name=\"{}\" attr.type=\"{}\"/>",
            index,
            hala_graph_xml_escape(&field.name),
            hala_graph_graphml_type(&field.kind)
        ));
    }
    if include_weight_field {
        lines.push(
            "  <key id=\"e_weight\" for=\"edge\" attr.name=\"weight\" attr.type=\"double\"/>"
                .to_owned(),
        );
    }
    lines.push(format!(
        "  <graph id=\"{}\" edgedefault=\"{}\">",
        hala_graph_xml_escape(&warehouse.metadata.object_id),
        if warehouse.metadata.directed {
            "directed"
        } else {
            "undirected"
        }
    ));

    for node in warehouse.nodes.iter().filter(|node| node.active) {
        lines.push(format!("    <node id=\"{}\">", node.node_id));
        for (index, field) in warehouse.node_fields.iter().enumerate() {
            if let Some(value) = node.attributes.get(&field.name) {
                lines.push(format!(
                    "      <data key=\"n{}\">{}</data>",
                    index,
                    hala_graph_xml_escape(&hala_graph_format_json_value(value))
                ));
            }
        }
        lines.push("    </node>".to_owned());
    }
    for (index, edge) in warehouse
        .edges
        .iter()
        .filter(|edge| edge.active)
        .enumerate()
    {
        lines.push(format!(
            "    <edge id=\"edge-{}\" source=\"{}\" target=\"{}\">",
            index, edge.src, edge.dst
        ));
        if include_weight_field {
            lines.push(format!(
                "      <data key=\"e_weight\">{}</data>",
                hala_graph_xml_escape(&hala_graph_format_number(edge.weight))
            ));
        }
        for (field_index, field) in warehouse.edge_fields.iter().enumerate() {
            if let Some(value) = edge.attributes.get(&field.name) {
                lines.push(format!(
                    "      <data key=\"e{}\">{}</data>",
                    field_index,
                    hala_graph_xml_escape(&hala_graph_format_json_value(value))
                ));
            }
        }
        lines.push("    </edge>".to_owned());
    }

    lines.push("  </graph>".to_owned());
    lines.push("</graphml>".to_owned());
    lines.join("\n")
}

pub fn hala_graph_gexf_payload(warehouse: &GraphWarehouseAsset) -> String {
    let mut lines = vec![
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>".to_owned(),
        "<gexf xmlns=\"http://www.gexf.net/1.3\" version=\"1.3\">".to_owned(),
        format!(
            "  <graph defaultedgetype=\"{}\" mode=\"static\">",
            if warehouse.metadata.directed {
                "directed"
            } else {
                "undirected"
            }
        ),
    ];

    if !warehouse.node_fields.is_empty() {
        lines.push("    <attributes class=\"node\">".to_owned());
        for (index, field) in warehouse.node_fields.iter().enumerate() {
            lines.push(format!(
                "      <attribute id=\"n{}\" title=\"{}\" type=\"{}\"/>",
                index,
                hala_graph_xml_escape(&field.name),
                hala_graph_graphml_type(&field.kind)
            ));
        }
        lines.push("    </attributes>".to_owned());
    }
    if !warehouse.edge_fields.is_empty() {
        lines.push("    <attributes class=\"edge\">".to_owned());
        for (index, field) in warehouse.edge_fields.iter().enumerate() {
            lines.push(format!(
                "      <attribute id=\"e{}\" title=\"{}\" type=\"{}\"/>",
                index,
                hala_graph_xml_escape(&field.name),
                hala_graph_graphml_type(&field.kind)
            ));
        }
        lines.push("    </attributes>".to_owned());
    }

    lines.push("    <nodes>".to_owned());
    for node in warehouse.nodes.iter().filter(|node| node.active) {
        let node_label = node
            .attributes
            .get("label")
            .map(hala_graph_format_json_value)
            .unwrap_or_else(|| node.node_id.to_string());
        lines.push(format!(
            "      <node id=\"{}\" label=\"{}\">",
            node.node_id,
            hala_graph_xml_escape(&node_label)
        ));
        if !warehouse.node_fields.is_empty() {
            lines.push("        <attvalues>".to_owned());
            for (index, field) in warehouse.node_fields.iter().enumerate() {
                if let Some(value) = node.attributes.get(&field.name) {
                    lines.push(format!(
                        "          <attvalue for=\"n{}\" value=\"{}\"/>",
                        index,
                        hala_graph_xml_escape(&hala_graph_format_json_value(value))
                    ));
                }
            }
            lines.push("        </attvalues>".to_owned());
        }
        lines.push("      </node>".to_owned());
    }
    lines.push("    </nodes>".to_owned());

    lines.push("    <edges>".to_owned());
    for (index, edge) in warehouse
        .edges
        .iter()
        .filter(|edge| edge.active)
        .enumerate()
    {
        lines.push(format!(
            "      <edge id=\"edge-{}\" source=\"{}\" target=\"{}\" weight=\"{}\">",
            index,
            edge.src,
            edge.dst,
            hala_graph_xml_escape(&hala_graph_format_number(edge.weight))
        ));
        if !warehouse.edge_fields.is_empty() {
            lines.push("        <attvalues>".to_owned());
            for (field_index, field) in warehouse.edge_fields.iter().enumerate() {
                if let Some(value) = edge.attributes.get(&field.name) {
                    lines.push(format!(
                        "          <attvalue for=\"e{}\" value=\"{}\"/>",
                        field_index,
                        hala_graph_xml_escape(&hala_graph_format_json_value(value))
                    ));
                }
            }
            lines.push("        </attvalues>".to_owned());
        }
        lines.push("      </edge>".to_owned());
    }
    lines.push("    </edges>".to_owned());
    lines.push("  </graph>".to_owned());
    lines.push("</gexf>".to_owned());
    lines.join("\n")
}

fn hala_graph_case_table_contract_ready(object_ids: &[&str]) -> Result<f64, GraphFrozenAssetError> {
    if object_ids.is_empty() {
        return Ok(0.0);
    }

    for object_id in object_ids {
        if !hala_graph_table_contracts_ready_for_warehouse(object_id)? {
            return Ok(0.0);
        }
    }

    Ok(1.0)
}

fn hala_graph_knowledge_acceptance_metrics() -> Result<BTreeMap<String, f64>, GraphFrozenAssetError>
{
    let knowledge = hala_graph_frozen_warehouse("knowledge_graph_warehouse")?;
    let compression = hala_graph_warehouse_compression_snapshot(&knowledge)?;
    let mut metrics = BTreeMap::new();

    metrics.insert(
        "correctness_floor".to_owned(),
        if !knowledge.version_trace.is_empty()
            && hala_graph_active_edge_count(&knowledge) == 7
            && compression.compression_ratio > 0.0
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "metadata_field_completion".to_owned(),
        hala_graph_metadata_field_completion(&knowledge.metadata),
    );
    metrics.insert(
        "diagnostic_trace_completeness".to_owned(),
        if !knowledge.diagnostics.is_empty() {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "version_trace_required".to_owned(),
        if !knowledge.version_trace.is_empty() {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "table_contract_ready".to_owned(),
        hala_graph_case_table_contract_ready(&[knowledge.metadata.object_id.as_str()])?,
    );

    Ok(metrics)
}

fn hala_graph_transport_replay_acceptance_metrics(
) -> Result<BTreeMap<String, f64>, GraphFrozenAssetError> {
    let manifest = hala_graph_frozen_acceptance_manifest("acceptance_manifest")?;
    let transport_base = hala_graph_frozen_warehouse("transport_graph_warehouse")?;
    let transport_replay = hala_graph_frozen_dynamic_replay("transport_dynamic_replay")?;
    let transport_expected = hala_graph_frozen_warehouse("transport_replayed_graph_warehouse")?;
    let transport_path = hala_graph_frozen_path_task("transport_path_task")?;
    let transport_flow = hala_graph_frozen_flow_benchmark("transport_flow_benchmark")?;
    let transport_materialized =
        hala_graph_materialize_dynamic_replay(&transport_base, &transport_replay)?;
    let transport_compare =
        hala_graph_compare_warehouses(&transport_materialized, &transport_expected);
    let transport_compression = hala_graph_warehouse_compression_snapshot(&transport_expected)?;
    let projected_storage_bytes = manifest.thresholds.get("min_edges").copied().unwrap_or(0.0)
        * transport_compression.bytes_per_active_edge;
    let min_nodes = manifest.thresholds.get("min_nodes").copied().unwrap_or(0.0);
    let projected_dense_bytes = min_nodes * min_nodes * 8.0;
    let projected_compression_ratio = if projected_storage_bytes > 0.0 {
        projected_dense_bytes / projected_storage_bytes
    } else {
        0.0
    };
    let transport_path_nodes = hala_graph_path_nodes(&transport_path)?;
    let mut metrics = BTreeMap::new();

    metrics.insert(
        "correctness_floor".to_owned(),
        if transport_compare.same_direction
            && transport_compare.same_node_count
            && transport_compare.same_edge_count
            && transport_compare.weight_l1_delta <= 1.0e-12
            && transport_path.source_object_id == transport_expected.metadata.object_id
            && transport_path_nodes == vec![0, 4]
            && transport_path
                .distance_by_node
                .get(&4)
                .map(|value| (*value - 6.0).abs() <= 1.0e-12)
                .unwrap_or(false)
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "min_compression_ratio".to_owned(),
        projected_compression_ratio,
    );
    metrics.insert(
        "sample_compression_ratio".to_owned(),
        transport_compression.compression_ratio,
    );
    metrics.insert(
        "flow_benchmark_ready".to_owned(),
        if transport_flow.source_object_id == transport_expected.metadata.object_id
            && transport_flow.algorithm == "edmonds_karp"
            && transport_flow.source_node == 0
            && transport_flow.sink_node == 4
            && (transport_flow.max_flow_value - 8.0).abs() <= 1.0e-12
            && (transport_flow.min_cut_value - 8.0).abs() <= 1.0e-12
            && transport_flow.source_partition_nodes == vec![0, 1, 2]
            && transport_flow.sink_partition_nodes == vec![3, 4]
            && transport_flow.augment_count == 2
            && transport_flow.benchmark_group == transport_path.benchmark_group
            && transport_flow.execution_chain
                == vec![
                    "warehouse_loaded".to_owned(),
                    "replay_applied".to_owned(),
                    "csr_csc_ready".to_owned(),
                    "max_flow_completed".to_owned(),
                    "min_cut_completed".to_owned(),
                ]
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "diagnostic_trace_completeness".to_owned(),
        if !transport_materialized.diagnostics.is_empty()
            && !transport_replay.diagnostics.is_empty()
            && !transport_path.diagnostics.is_empty()
            && !transport_flow.diagnostics.is_empty()
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "version_trace_required".to_owned(),
        if !transport_materialized.version_trace.is_empty()
            && !transport_replay.version_trace.is_empty()
            && !transport_path.version_trace.is_empty()
            && !transport_flow.version_trace.is_empty()
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "table_contract_ready".to_owned(),
        hala_graph_case_table_contract_ready(&[
            transport_base.metadata.object_id.as_str(),
            transport_expected.metadata.object_id.as_str(),
        ])?,
    );

    Ok(metrics)
}

fn hala_graph_community_acceptance_metrics() -> Result<BTreeMap<String, f64>, GraphFrozenAssetError>
{
    let community = hala_graph_frozen_warehouse("community_network_warehouse")?;
    let community_report = hala_graph_frozen_community_report("community_report")?;
    let community_count = community_report
        .membership_by_node
        .values()
        .copied()
        .collect::<BTreeSet<usize>>()
        .len();
    let mut metrics = BTreeMap::new();

    metrics.insert(
        "correctness_floor".to_owned(),
        if community_report.source_object_id == community.metadata.object_id
            && community_report.membership_by_node.len() == community.nodes.len()
            && community_report.community_count == community_count
            && community_report.status == "ok"
        {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "bridge_count_min".to_owned(),
        community_report.bridge_edges.len() as f64,
    );
    metrics.insert(
        "diagnostic_trace_completeness".to_owned(),
        if !community.diagnostics.is_empty() && !community_report.diagnostics.is_empty() {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "version_trace_required".to_owned(),
        if !community.version_trace.is_empty() && !community_report.version_trace.is_empty() {
            1.0
        } else {
            0.0
        },
    );
    metrics.insert(
        "table_contract_ready".to_owned(),
        hala_graph_case_table_contract_ready(&[community.metadata.object_id.as_str()])?,
    );

    Ok(metrics)
}

fn hala_graph_acceptance_all_passed() -> Result<bool, GraphFrozenAssetError> {
    let manifest = hala_graph_frozen_acceptance_manifest("acceptance_manifest")?;
    let knowledge_metrics = hala_graph_knowledge_acceptance_metrics()?;
    let transport_metrics = hala_graph_transport_replay_acceptance_metrics()?;
    let community_metrics = hala_graph_community_acceptance_metrics()?;

    for case in &manifest.cases {
        let metrics = match case.case_id.as_str() {
            "knowledge_graph_warehouse_freeze_sample" => &knowledge_metrics,
            "transport_replay_path_chain" => &transport_metrics,
            "community_report_bridge_baseline" => &community_metrics,
            _ => {
                return Err(GraphFrozenAssetError::Validation {
                    name: manifest.manifest_id.clone(),
                    reason: format!("unsupported acceptance case `{}`", case.case_id),
                });
            }
        };

        if !hala_graph_thresholds_met(metrics, &case.thresholds) {
            return Ok(false);
        }
    }

    Ok(true)
}

pub fn hala_graph_first_usable_readiness_report(
) -> Result<GraphFirstUsableReadinessReport, GraphFrozenAssetError> {
    let packet = hala_graph_frozen_foundation_packet("foundation_packet")?;
    let foundation_report = hala_graph_foundation_readiness_report();
    let missing_delivery_categories = hala_graph_missing_delivery_categories(&packet);
    let pending_promotion_ids =
        hala_graph_pending_promotion_ids(&packet, HALA_GRAPH_FIRST_USABLE_TARGET_STAGE);
    let blocking_bridge_ids = hala_graph_blocking_bridge_ids(&packet);
    let acceptance_all_passed = hala_graph_acceptance_all_passed()?;
    let foundation_ready =
        foundation_report.passed && acceptance_all_passed && missing_delivery_categories.is_empty();
    let mut blocking_reasons = Vec::new();

    if !foundation_ready {
        blocking_reasons.push("graph foundation freeze is not yet green".to_owned());
    }
    if !acceptance_all_passed {
        blocking_reasons.push("graph acceptance cases are still failing".to_owned());
    }
    if pending_promotion_ids.is_empty() {
        blocking_reasons.push("first usable graph promotion queue is empty".to_owned());
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push(
            "one or more graph bridge references are missing first usable exit plans".to_owned(),
        );
    }
    if !missing_delivery_categories.is_empty() {
        blocking_reasons
            .push("graph stage deliverables are missing required delivery categories".to_owned());
    }

    Ok(GraphFirstUsableReadinessReport {
        packet_id: packet.packet,
        current_stage: packet.stage,
        target_stage: HALA_GRAPH_FIRST_USABLE_TARGET_STAGE.to_owned(),
        target_stage_focus: HALA_GRAPH_FIRST_USABLE_TARGET_FOCUS.to_owned(),
        status: if blocking_reasons.is_empty() {
            "ready".to_owned()
        } else {
            "blocked".to_owned()
        },
        ready: blocking_reasons.is_empty(),
        foundation_ready,
        acceptance_all_passed,
        public_capability_count: packet.public_capabilities.len(),
        internal_validation_capability_count: packet.internal_validation_only_capabilities.len(),
        deliverable_count: packet.stage_deliverables.len(),
        integration_target_count: packet.integration_targets.len(),
        hardware_lane_count: packet.hardware_evaluation_lanes.len(),
        pending_promotion_ids,
        blocking_bridge_ids,
        missing_delivery_categories,
        blocking_reasons,
    })
}

pub fn hala_graph_first_usable_promotion_gates(
) -> Result<Vec<GraphFirstUsablePromotionGate>, GraphFrozenAssetError> {
    let packet = hala_graph_frozen_foundation_packet("foundation_packet")?;
    let transport_metrics = hala_graph_transport_replay_acceptance_metrics()?;
    let knowledge = hala_graph_frozen_warehouse("knowledge_graph_warehouse")?;
    let transport_expected = hala_graph_frozen_warehouse("transport_replayed_graph_warehouse")?;
    let path_task = hala_graph_frozen_path_task("transport_path_task")?;
    let graphml_payload = hala_graph_graphml_payload(&transport_expected);
    let gexf_payload = hala_graph_gexf_payload(&knowledge);
    let graphml_ready = hala_graph_exportable_format_ready(&transport_expected, "graphml")
        && graphml_payload.contains("attr.name=\"weight\"")
        && graphml_payload.contains("key=\"e_weight\">6</data>")
        && graphml_payload.matches("<node ").count()
            == hala_graph_active_node_count(&transport_expected)
        && graphml_payload.matches("<edge ").count()
            == hala_graph_active_edge_count(&transport_expected);
    let gexf_ready = hala_graph_exportable_format_ready(&knowledge, "gexf")
        && gexf_payload.contains("weight=\"1\"")
        && gexf_payload.contains("label=\"HaLa\"")
        && gexf_payload.matches("<node ").count() == hala_graph_active_node_count(&knowledge)
        && gexf_payload.matches("<edge ").count() == hala_graph_active_edge_count(&knowledge);
    let stable_counter_ready = path_task.algorithm == "multi_source_dijkstra"
        && path_task.push_count == 6
        && path_task.pop_count == 6
        && path_task.relax_count == 4
        && path_task.benchmark_group == "graph_path_stable_chain";
    let execution_chain_ready = path_task.execution_chain
        == vec![
            "warehouse_loaded".to_owned(),
            "replay_applied".to_owned(),
            "csr_csc_ready".to_owned(),
            "multi_source_dijkstra_completed".to_owned(),
        ];
    let target_distance_ready = path_task.source_nodes == vec![0, 1]
        && path_task.target_node == 4
        && path_task
            .distance_by_node
            .get(&4)
            .map(|value| (*value - 6.0).abs() <= 1.0e-12)
            .unwrap_or(false)
        && path_task.parent_by_node.get(&4) == Some(&Some(0));
    let mut gates = Vec::new();

    for rule in packet.promotion_rules {
        if rule.target_stage != HALA_GRAPH_FIRST_USABLE_TARGET_STAGE {
            continue;
        }

        match rule.capability_id.as_str() {
            "csr_csc_compression" => {
                let mut metrics = BTreeMap::new();
                metrics.insert(
                    "correctness_floor".to_owned(),
                    transport_metrics
                        .get("correctness_floor")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "interop_graphml_ready".to_owned(),
                    if graphml_ready { 1.0 } else { 0.0 },
                );
                metrics.insert(
                    "interop_gexf_ready".to_owned(),
                    if gexf_ready { 1.0 } else { 0.0 },
                );
                metrics.insert(
                    "projected_compression_ratio".to_owned(),
                    transport_metrics
                        .get("min_compression_ratio")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "sample_compression_ratio".to_owned(),
                    transport_metrics
                        .get("sample_compression_ratio")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "flow_benchmark_ready".to_owned(),
                    transport_metrics
                        .get("flow_benchmark_ready")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "diagnostic_trace_completeness".to_owned(),
                    transport_metrics
                        .get("diagnostic_trace_completeness")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "version_trace_required".to_owned(),
                    transport_metrics
                        .get("version_trace_required")
                        .copied()
                        .unwrap_or(0.0),
                );
                let ready = metrics["correctness_floor"] >= 0.999
                    && metrics["interop_graphml_ready"] >= 1.0
                    && metrics["interop_gexf_ready"] >= 1.0
                    && metrics["projected_compression_ratio"] >= 2.5
                    && metrics["flow_benchmark_ready"] >= 1.0
                    && metrics["diagnostic_trace_completeness"] >= 1.0
                    && metrics["version_trace_required"] >= 1.0;

                gates.push(GraphFirstUsablePromotionGate {
                    capability_id: rule.capability_id,
                    current_state: rule.current_state,
                    target_state: rule.target_state,
                    target_stage: rule.target_stage,
                    status: if ready {
                        "ready".to_owned()
                    } else {
                        "blocked".to_owned()
                    },
                    ready,
                    metrics,
                    condition: rule.condition,
                    summary: if ready {
                        "GraphML and GEXF interop stay green and the projected CSR/CSC compression ratio clears the first usable gate.".to_owned()
                    } else {
                        "CSR/CSC promotion is blocked because interop parity or compression gate metrics are below the first usable target.".to_owned()
                    },
                });
            }
            "path_analysis_task_sheet" => {
                let mut metrics = BTreeMap::new();
                metrics.insert(
                    "correctness_floor".to_owned(),
                    transport_metrics
                        .get("correctness_floor")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "stable_counter_ready".to_owned(),
                    if stable_counter_ready { 1.0 } else { 0.0 },
                );
                metrics.insert(
                    "execution_chain_ready".to_owned(),
                    if execution_chain_ready { 1.0 } else { 0.0 },
                );
                metrics.insert(
                    "target_distance_ready".to_owned(),
                    if target_distance_ready { 1.0 } else { 0.0 },
                );
                metrics.insert(
                    "diagnostic_trace_completeness".to_owned(),
                    transport_metrics
                        .get("diagnostic_trace_completeness")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "version_trace_required".to_owned(),
                    transport_metrics
                        .get("version_trace_required")
                        .copied()
                        .unwrap_or(0.0),
                );
                metrics.insert(
                    "table_contract_ready".to_owned(),
                    transport_metrics
                        .get("table_contract_ready")
                        .copied()
                        .unwrap_or(0.0),
                );
                let ready = metrics["correctness_floor"] >= 0.999
                    && metrics["stable_counter_ready"] >= 1.0
                    && metrics["execution_chain_ready"] >= 1.0
                    && metrics["target_distance_ready"] >= 1.0
                    && metrics["diagnostic_trace_completeness"] >= 1.0
                    && metrics["version_trace_required"] >= 1.0
                    && metrics["table_contract_ready"] >= 1.0;

                gates.push(GraphFirstUsablePromotionGate {
                    capability_id: rule.capability_id,
                    current_state: rule.current_state,
                    target_state: rule.target_state,
                    target_stage: rule.target_stage,
                    status: if ready {
                        "ready".to_owned()
                    } else {
                        "blocked".to_owned()
                    },
                    ready,
                    metrics,
                    condition: rule.condition,
                    summary: if ready {
                        "Path-task diagnostics, lineage, counters, and execution-chain checkpoints remain stable across the replayed transport sample.".to_owned()
                    } else {
                        "Path-task promotion is blocked because the replayed transport gate did not keep stable counters, lineage, or diagnostics.".to_owned()
                    },
                });
            }
            _ => {}
        }
    }

    Ok(gates)
}

/// Adjacency list graph
pub struct Graph {
    pub n: usize,
    pub directed: bool,
    adj: Vec<Vec<(usize, f64)>>,
}

impl Graph {
    pub fn new(n: usize, directed: bool) -> Self {
        Graph {
            n,
            directed,
            adj: vec![Vec::new(); n],
        }
    }

    pub fn add_edge(&mut self, u: usize, v: usize, weight: f64) {
        self.adj[u].push((v, weight));
        if !self.directed {
            self.adj[v].push((u, weight));
        }
    }

    pub fn neighbors(&self, u: usize) -> &[(usize, f64)] {
        &self.adj[u]
    }

    pub fn num_edges(&self) -> usize {
        let total: usize = self.adj.iter().map(|v| v.len()).sum();
        if self.directed {
            total
        } else {
            total / 2
        }
    }
}

// ── Shortest paths ──

/// Dijkstra's algorithm. Returns (distances, predecessors).
pub fn dijkstra(g: &Graph, src: usize) -> (Vec<f64>, Vec<Option<usize>>) {
    let mut dist = vec![f64::INFINITY; g.n];
    let mut prev: Vec<Option<usize>> = vec![None; g.n];
    dist[src] = 0.0;

    // Min-heap of (distance, node). We use Reverse for min ordering on the
    // bit-representation of f64 so that NaN is not a concern for normal inputs.
    let mut heap: BinaryHeap<Reverse<(u64, usize)>> = BinaryHeap::new();
    heap.push(Reverse((0u64, src)));

    while let Some(Reverse((d_bits, u))) = heap.pop() {
        let d = f64::from_bits(d_bits);
        if d > dist[u] {
            continue;
        }
        for &(v, w) in g.neighbors(u) {
            let nd = d + w;
            if nd < dist[v] {
                dist[v] = nd;
                prev[v] = Some(u);
                heap.push(Reverse((nd.to_bits(), v)));
            }
        }
    }

    (dist, prev)
}

/// Bellman-Ford algorithm. Returns Err if a negative cycle is reachable from src.
pub fn bellman_ford(g: &Graph, src: usize) -> Result<(Vec<f64>, Vec<Option<usize>>), &'static str> {
    let mut dist = vec![f64::INFINITY; g.n];
    let mut prev: Vec<Option<usize>> = vec![None; g.n];
    dist[src] = 0.0;

    for _ in 0..g.n - 1 {
        let mut changed = false;
        for u in 0..g.n {
            if dist[u] == f64::INFINITY {
                continue;
            }
            for &(v, w) in g.neighbors(u) {
                if dist[u] + w < dist[v] {
                    dist[v] = dist[u] + w;
                    prev[v] = Some(u);
                    changed = true;
                }
            }
        }
        if !changed {
            break;
        }
    }

    // Check for negative cycles
    for u in 0..g.n {
        if dist[u] == f64::INFINITY {
            continue;
        }
        for &(v, w) in g.neighbors(u) {
            if dist[u] + w < dist[v] {
                return Err("Negative cycle detected");
            }
        }
    }

    Ok((dist, prev))
}

/// Floyd-Warshall all-pairs shortest paths.
pub fn floyd_warshall(g: &Graph) -> Vec<Vec<f64>> {
    let mut dist = vec![vec![f64::INFINITY; g.n]; g.n];
    for i in 0..g.n {
        dist[i][i] = 0.0;
    }
    for u in 0..g.n {
        for &(v, w) in g.neighbors(u) {
            if w < dist[u][v] {
                dist[u][v] = w;
            }
        }
    }
    for k in 0..g.n {
        for i in 0..g.n {
            if dist[i][k] == f64::INFINITY {
                continue;
            }
            for j in 0..g.n {
                let through_k = dist[i][k] + dist[k][j];
                if through_k < dist[i][j] {
                    dist[i][j] = through_k;
                }
            }
        }
    }
    dist
}

/// A* search. Returns Some((cost, path)) or None if unreachable.
pub fn astar(
    g: &Graph,
    src: usize,
    dst: usize,
    h: &dyn Fn(usize) -> f64,
) -> Option<(f64, Vec<usize>)> {
    let mut g_score = vec![f64::INFINITY; g.n];
    let mut prev: Vec<Option<usize>> = vec![None; g.n];
    let mut closed = vec![false; g.n];
    g_score[src] = 0.0;

    // (f_score bits, node)
    let mut open: BinaryHeap<Reverse<(u64, usize)>> = BinaryHeap::new();
    let f0 = h(src);
    open.push(Reverse((f0.to_bits(), src)));

    while let Some(Reverse((_f_bits, u))) = open.pop() {
        if u == dst {
            // Reconstruct path
            let mut path = Vec::new();
            let mut cur = Some(dst);
            while let Some(node) = cur {
                path.push(node);
                cur = prev[node];
            }
            path.reverse();
            return Some((g_score[dst], path));
        }
        if closed[u] {
            continue;
        }
        closed[u] = true;

        for &(v, w) in g.neighbors(u) {
            if closed[v] {
                continue;
            }
            let tentative = g_score[u] + w;
            if tentative < g_score[v] {
                g_score[v] = tentative;
                prev[v] = Some(u);
                let f = tentative + h(v);
                open.push(Reverse((f.to_bits(), v)));
            }
        }
    }

    None
}

// ── Traversal ──

/// Breadth-first search returning visit order.
pub fn bfs(g: &Graph, src: usize) -> Vec<usize> {
    let mut visited = vec![false; g.n];
    let mut order = Vec::new();
    let mut queue = VecDeque::new();
    visited[src] = true;
    queue.push_back(src);
    while let Some(u) = queue.pop_front() {
        order.push(u);
        for &(v, _) in g.neighbors(u) {
            if !visited[v] {
                visited[v] = true;
                queue.push_back(v);
            }
        }
    }
    order
}

/// Depth-first search returning visit order (iterative).
pub fn dfs(g: &Graph, src: usize) -> Vec<usize> {
    let mut visited = vec![false; g.n];
    let mut order = Vec::new();
    let mut stack = vec![src];
    while let Some(u) = stack.pop() {
        if visited[u] {
            continue;
        }
        visited[u] = true;
        order.push(u);
        // Push neighbors in reverse so that the smallest index is visited first
        for &(v, _) in g.neighbors(u).iter().rev() {
            if !visited[v] {
                stack.push(v);
            }
        }
    }
    order
}

/// Kahn's algorithm for topological sort. Returns Err if the graph has a cycle.
pub fn topological_sort(g: &Graph) -> Result<Vec<usize>, &'static str> {
    if !g.directed {
        return Err("Topological sort requires a directed graph");
    }
    let mut in_degree = vec![0usize; g.n];
    for u in 0..g.n {
        for &(v, _) in g.neighbors(u) {
            in_degree[v] += 1;
        }
    }
    let mut queue: VecDeque<usize> = VecDeque::new();
    for i in 0..g.n {
        if in_degree[i] == 0 {
            queue.push_back(i);
        }
    }
    let mut order = Vec::with_capacity(g.n);
    while let Some(u) = queue.pop_front() {
        order.push(u);
        for &(v, _) in g.neighbors(u) {
            in_degree[v] -= 1;
            if in_degree[v] == 0 {
                queue.push_back(v);
            }
        }
    }
    if order.len() != g.n {
        Err("Graph contains a cycle")
    } else {
        Ok(order)
    }
}

// ── Connectivity ──

/// Connected components for undirected graphs via BFS.
pub fn connected_components(g: &Graph) -> Vec<Vec<usize>> {
    let mut visited = vec![false; g.n];
    let mut components = Vec::new();
    for start in 0..g.n {
        if visited[start] {
            continue;
        }
        let mut comp = Vec::new();
        let mut queue = VecDeque::new();
        visited[start] = true;
        queue.push_back(start);
        while let Some(u) = queue.pop_front() {
            comp.push(u);
            for &(v, _) in g.neighbors(u) {
                if !visited[v] {
                    visited[v] = true;
                    queue.push_back(v);
                }
            }
        }
        components.push(comp);
    }
    components
}

/// Tarjan's algorithm for strongly connected components (directed graphs).
pub fn strongly_connected_components(g: &Graph) -> Vec<Vec<usize>> {
    struct TarjanState {
        index_counter: usize,
        stack: Vec<usize>,
        on_stack: Vec<bool>,
        index: Vec<Option<usize>>,
        lowlink: Vec<usize>,
        result: Vec<Vec<usize>>,
    }

    fn strongconnect(u: usize, g: &Graph, state: &mut TarjanState) {
        state.index[u] = Some(state.index_counter);
        state.lowlink[u] = state.index_counter;
        state.index_counter += 1;
        state.stack.push(u);
        state.on_stack[u] = true;

        for &(v, _) in g.neighbors(u) {
            if state.index[v].is_none() {
                strongconnect(v, g, state);
                state.lowlink[u] = state.lowlink[u].min(state.lowlink[v]);
            } else if state.on_stack[v] {
                state.lowlink[u] = state.lowlink[u].min(state.index[v].unwrap());
            }
        }

        if state.lowlink[u] == state.index[u].unwrap() {
            let mut comp = Vec::new();
            loop {
                let w = state.stack.pop().unwrap();
                state.on_stack[w] = false;
                comp.push(w);
                if w == u {
                    break;
                }
            }
            state.result.push(comp);
        }
    }

    let mut state = TarjanState {
        index_counter: 0,
        stack: Vec::new(),
        on_stack: vec![false; g.n],
        index: vec![None; g.n],
        lowlink: vec![0; g.n],
        result: Vec::new(),
    };

    for u in 0..g.n {
        if state.index[u].is_none() {
            strongconnect(u, g, &mut state);
        }
    }

    state.result
}

/// Check if an undirected graph is bipartite using BFS 2-coloring.
pub fn is_bipartite(g: &Graph) -> bool {
    let mut color: Vec<Option<bool>> = vec![None; g.n];
    for start in 0..g.n {
        if color[start].is_some() {
            continue;
        }
        color[start] = Some(true);
        let mut queue = VecDeque::new();
        queue.push_back(start);
        while let Some(u) = queue.pop_front() {
            let c = color[u].unwrap();
            for &(v, _) in g.neighbors(u) {
                match color[v] {
                    None => {
                        color[v] = Some(!c);
                        queue.push_back(v);
                    }
                    Some(vc) => {
                        if vc == c {
                            return false;
                        }
                    }
                }
            }
        }
    }
    true
}

// ── MST ──

/// Union-Find (Disjoint Set Union) for Kruskal's algorithm.
struct UnionFind {
    parent: Vec<usize>,
    rank: Vec<usize>,
}

impl UnionFind {
    fn new(n: usize) -> Self {
        UnionFind {
            parent: (0..n).collect(),
            rank: vec![0; n],
        }
    }

    fn find(&mut self, x: usize) -> usize {
        if self.parent[x] != x {
            self.parent[x] = self.find(self.parent[x]);
        }
        self.parent[x]
    }

    fn union(&mut self, x: usize, y: usize) -> bool {
        let rx = self.find(x);
        let ry = self.find(y);
        if rx == ry {
            return false;
        }
        if self.rank[rx] < self.rank[ry] {
            self.parent[rx] = ry;
        } else if self.rank[rx] > self.rank[ry] {
            self.parent[ry] = rx;
        } else {
            self.parent[ry] = rx;
            self.rank[rx] += 1;
        }
        true
    }
}

/// Kruskal's MST. Returns (total_weight, edges).
pub fn kruskal(g: &Graph) -> (f64, Vec<(usize, usize, f64)>) {
    let mut edges: Vec<(usize, usize, f64)> = Vec::new();
    for u in 0..g.n {
        for &(v, w) in g.neighbors(u) {
            if !g.directed && u < v {
                edges.push((u, v, w));
            } else if g.directed {
                edges.push((u, v, w));
            }
        }
    }
    // Sort by weight using total_cmp for robust f64 ordering
    edges.sort_by(|a, b| a.2.partial_cmp(&b.2).unwrap());

    let mut uf = UnionFind::new(g.n);
    let mut mst = Vec::new();
    let mut total = 0.0;

    for (u, v, w) in edges {
        if uf.union(u, v) {
            total += w;
            mst.push((u, v, w));
        }
    }

    (total, mst)
}

/// Prim's MST. Returns (total_weight, edges).
pub fn prim(g: &Graph) -> (f64, Vec<(usize, usize, f64)>) {
    if g.n == 0 {
        return (0.0, Vec::new());
    }
    let mut in_mst = vec![false; g.n];
    let mut mst_edges: Vec<(usize, usize, f64)> = Vec::new();
    let mut total = 0.0;

    // (weight_bits, target, from)
    let mut heap: BinaryHeap<Reverse<(u64, usize, usize)>> = BinaryHeap::new();
    in_mst[0] = true;
    for &(v, w) in g.neighbors(0) {
        heap.push(Reverse((w.to_bits(), v, 0)));
    }

    while let Some(Reverse((w_bits, u, from))) = heap.pop() {
        if in_mst[u] {
            continue;
        }
        in_mst[u] = true;
        let w = f64::from_bits(w_bits);
        total += w;
        mst_edges.push((from, u, w));

        for &(v, wt) in g.neighbors(u) {
            if !in_mst[v] {
                heap.push(Reverse((wt.to_bits(), v, u)));
            }
        }
    }

    (total, mst_edges)
}

// ── Network flow ──

/// Edmonds-Karp max flow (BFS-based Ford-Fulkerson).
pub fn max_flow_edmonds_karp(g: &Graph, source: usize, sink: usize) -> f64 {
    let n = g.n;
    // Build capacity matrix from the graph
    let mut capacity = vec![vec![0.0f64; n]; n];
    for u in 0..n {
        for &(v, w) in g.neighbors(u) {
            capacity[u][v] += w;
        }
    }

    // Build adjacency list for the residual graph (includes reverse edges)
    let mut res_adj: Vec<Vec<usize>> = vec![Vec::new(); n];
    for u in 0..n {
        for v in 0..n {
            if capacity[u][v] > 0.0 {
                res_adj[u].push(v);
                res_adj[v].push(u); // reverse edge
            }
        }
    }
    // Deduplicate
    for u in 0..n {
        res_adj[u].sort();
        res_adj[u].dedup();
    }

    let mut flow_total = 0.0;

    loop {
        // BFS to find augmenting path
        let mut parent: Vec<Option<usize>> = vec![None; n];
        let mut visited = vec![false; n];
        visited[source] = true;
        let mut queue = VecDeque::new();
        queue.push_back(source);

        while let Some(u) = queue.pop_front() {
            if u == sink {
                break;
            }
            for &v in &res_adj[u] {
                if !visited[v] && capacity[u][v] > 1e-12 {
                    visited[v] = true;
                    parent[v] = Some(u);
                    queue.push_back(v);
                }
            }
        }

        if !visited[sink] {
            break;
        }

        // Find bottleneck
        let mut bottleneck = f64::INFINITY;
        let mut v = sink;
        while let Some(u) = parent[v] {
            bottleneck = bottleneck.min(capacity[u][v]);
            v = u;
        }

        // Update residual capacities
        let mut v = sink;
        while let Some(u) = parent[v] {
            capacity[u][v] -= bottleneck;
            capacity[v][u] += bottleneck;
            v = u;
        }

        flow_total += bottleneck;
    }

    flow_total
}

// ── Coloring ──

/// Greedy graph coloring. Returns a vector where result[i] is the color of node i.
pub fn greedy_coloring(g: &Graph) -> Vec<usize> {
    let mut result = vec![usize::MAX; g.n];

    for u in 0..g.n {
        let mut used_colors = HashSet::new();
        for &(v, _) in g.neighbors(u) {
            if result[v] != usize::MAX {
                used_colors.insert(result[v]);
            }
        }
        // Find the smallest available color
        let mut color = 0;
        while used_colors.contains(&color) {
            color += 1;
        }
        result[u] = color;
    }

    result
}

// ── Centrality ──

/// Degree centrality: degree(v) / (n - 1).
pub fn degree_centrality(g: &Graph) -> Vec<f64> {
    let denom = if g.n <= 1 { 1.0 } else { (g.n - 1) as f64 };
    (0..g.n)
        .map(|u| g.neighbors(u).len() as f64 / denom)
        .collect()
}

/// Betweenness centrality using Brandes' algorithm.
pub fn betweenness_centrality(g: &Graph) -> Vec<f64> {
    let n = g.n;
    let mut cb = vec![0.0f64; n];

    for s in 0..n {
        let mut stack: Vec<usize> = Vec::new();
        let mut pred: Vec<Vec<usize>> = vec![Vec::new(); n];
        let mut sigma = vec![0.0f64; n];
        sigma[s] = 1.0;
        let mut dist: Vec<i64> = vec![-1; n];
        dist[s] = 0;

        let mut queue = VecDeque::new();
        queue.push_back(s);

        while let Some(v) = queue.pop_front() {
            stack.push(v);
            for &(w, _) in g.neighbors(v) {
                // First visit
                if dist[w] < 0 {
                    dist[w] = dist[v] + 1;
                    queue.push_back(w);
                }
                // Shortest path via v?
                if dist[w] == dist[v] + 1 {
                    sigma[w] += sigma[v];
                    pred[w].push(v);
                }
            }
        }

        let mut delta = vec![0.0f64; n];
        while let Some(w) = stack.pop() {
            for &v in &pred[w] {
                delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
            }
            if w != s {
                cb[w] += delta[w];
            }
        }
    }

    // For undirected graphs, each pair is counted twice
    if !g.directed {
        for v in cb.iter_mut() {
            *v /= 2.0;
        }
    }

    cb
}

/// PageRank algorithm.
pub fn pagerank(g: &Graph, damping: f64, max_iter: usize, tol: f64) -> Vec<f64> {
    let n = g.n;
    if n == 0 {
        return Vec::new();
    }
    let mut rank = vec![1.0 / n as f64; n];
    let mut new_rank = vec![0.0f64; n];

    // Precompute out-degree
    let out_deg: Vec<usize> = (0..n).map(|u| g.neighbors(u).len()).collect();

    for _ in 0..max_iter {
        // Dangling node mass (nodes with no outgoing edges)
        let dangling_sum: f64 = (0..n).filter(|&u| out_deg[u] == 0).map(|u| rank[u]).sum();

        for i in 0..n {
            new_rank[i] = (1.0 - damping) / n as f64 + damping * dangling_sum / n as f64;
        }

        for u in 0..n {
            if out_deg[u] > 0 {
                let share = damping * rank[u] / out_deg[u] as f64;
                for &(v, _) in g.neighbors(u) {
                    new_rank[v] += share;
                }
            }
        }

        // Check convergence
        let diff: f64 = rank
            .iter()
            .zip(new_rank.iter())
            .map(|(a, b)| (a - b).abs())
            .sum();

        std::mem::swap(&mut rank, &mut new_rank);

        if diff < tol {
            break;
        }
    }

    rank
}

#[cfg(test)]
mod tests {
    use super::*;

    fn assert_graph_warehouse_loads(
        name: &str,
        expected_path: &str,
        expected_object_id: &str,
        expected_object_name: &str,
        expected_compare_group: &str,
        expected_node_count: usize,
        expected_edge_count: usize,
    ) {
        let warehouse = hala_graph_frozen_warehouse(name).unwrap();

        assert_eq!(warehouse.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            warehouse.metadata.object_kind,
            HALA_GRAPH_WAREHOUSE_OBJECT_KIND
        );
        assert_eq!(
            warehouse.workspace_object_kind,
            HALA_GRAPH_WAREHOUSE_OBJECT_KIND
        );
        assert_eq!(warehouse.formal_asset_path, expected_path);
        assert_eq!(warehouse.metadata.object_id, expected_object_id);
        assert_eq!(warehouse.metadata.object_name, expected_object_name);
        assert_eq!(warehouse.compare_group, expected_compare_group);
        assert_eq!(warehouse.nodes.len(), expected_node_count);
        assert_eq!(warehouse.edges.len(), expected_edge_count);
        assert!(!warehouse.node_fields.is_empty());
        assert!(!warehouse.edge_fields.is_empty());
        assert!(!warehouse.diagnostics.is_empty());
        assert!(!warehouse.version_trace.is_empty());
        assert_eq!(
            warehouse.formal_asset_path,
            hala_graph_frozen_asset_path(name).unwrap()
        );
    }

    fn assert_graph_dynamic_replay_loads(
        name: &str,
        expected_path: &str,
        expected_base_object_id: &str,
        expected_result_object_id: &str,
        expected_event_count: usize,
        expected_workflow_lane_count: usize,
        expected_diagnostic_count: usize,
        expected_version_trace_count: usize,
    ) {
        let replay = hala_graph_frozen_dynamic_replay(name).unwrap();

        assert_eq!(replay.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            replay.metadata.object_kind,
            HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND
        );
        assert_eq!(replay.formal_asset_path, expected_path);
        assert_eq!(replay.base_object_id, expected_base_object_id);
        assert_eq!(replay.result_metadata.object_id, expected_result_object_id);
        assert_eq!(
            replay.result_metadata.object_kind,
            HALA_GRAPH_WAREHOUSE_OBJECT_KIND
        );
        assert_eq!(replay.events.len(), expected_event_count);
        assert_eq!(replay.workflow_lanes.len(), expected_workflow_lane_count);
        assert_eq!(replay.diagnostics.len(), expected_diagnostic_count);
        assert_eq!(replay.version_trace.len(), expected_version_trace_count);
        assert!(!replay.result_acceptance_case_ids.is_empty());
        assert!(replay
            .events
            .windows(2)
            .all(|events| events[0].timestamp_us <= events[1].timestamp_us));
        assert_eq!(
            replay.formal_asset_path,
            hala_graph_frozen_asset_path(name).unwrap()
        );
    }

    fn assert_graph_path_task_loads(
        name: &str,
        expected_path: &str,
        expected_source_object_id: &str,
        expected_object_id: &str,
        expected_algorithm: &str,
        expected_source_nodes: &[usize],
        expected_target_node: usize,
        expected_execution_chain_len: usize,
    ) {
        let path_task = hala_graph_frozen_path_task(name).unwrap();

        assert_eq!(path_task.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            path_task.metadata.object_kind,
            HALA_GRAPH_PATH_TASK_OBJECT_KIND
        );
        assert_eq!(path_task.formal_asset_path, expected_path);
        assert_eq!(path_task.source_object_id, expected_source_object_id);
        assert_eq!(path_task.metadata.object_id, expected_object_id);
        assert_eq!(path_task.algorithm, expected_algorithm);
        assert_eq!(path_task.source_nodes, expected_source_nodes);
        assert_eq!(path_task.target_node, expected_target_node);
        assert_eq!(
            path_task.execution_chain.len(),
            expected_execution_chain_len
        );
        assert_eq!(path_task.push_count, 6);
        assert_eq!(path_task.pop_count, 6);
        assert_eq!(path_task.relax_count, 4);
        assert_eq!(path_task.benchmark_group, "graph_path_stable_chain");
        assert_eq!(path_task.status, "ok");
        assert_eq!(path_task.distance_by_node.get(&4), Some(&6.0));
        assert_eq!(path_task.parent_by_node.get(&4), Some(&Some(0)));
        assert!(!path_task.workflow_lanes.is_empty());
        assert!(!path_task.diagnostics.is_empty());
        assert!(!path_task.version_trace.is_empty());
        assert_eq!(
            path_task.formal_asset_path,
            hala_graph_frozen_asset_path(name).unwrap()
        );
    }

    fn assert_graph_community_report_loads(
        name: &str,
        expected_path: &str,
        expected_source_object_id: &str,
        expected_object_id: &str,
        expected_algorithm: &str,
        expected_community_count: usize,
        expected_bridge_count: usize,
    ) {
        let report = hala_graph_frozen_community_report(name).unwrap();

        assert_eq!(report.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            report.metadata.object_kind,
            HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND
        );
        assert_eq!(report.formal_asset_path, expected_path);
        assert_eq!(report.source_object_id, expected_source_object_id);
        assert_eq!(report.metadata.object_id, expected_object_id);
        assert_eq!(report.algorithm, expected_algorithm);
        assert_eq!(report.community_count, expected_community_count);
        assert_eq!(report.bridge_edges.len(), expected_bridge_count);
        assert_eq!(report.status, "ok");
        assert_eq!(report.iteration_count, 2);
        assert_eq!(report.scc_count, 0);
        assert_eq!(report.membership_by_node.len(), 8);
        assert_eq!(report.membership_by_node.get(&0), Some(&0));
        assert_eq!(report.membership_by_node.get(&7), Some(&2));
        assert!(report.modularity > 0.5);
        assert!(!report.workflow_lanes.is_empty());
        assert!(!report.diagnostics.is_empty());
        assert!(!report.version_trace.is_empty());
        assert_eq!(
            report.formal_asset_path,
            hala_graph_frozen_asset_path(name).unwrap()
        );
    }

    fn assert_graph_foundation_packet_loads(name: &str) {
        let packet = hala_graph_frozen_foundation_packet(name).unwrap();

        assert_eq!(packet.packet, HALA_GRAPH_FOUNDATION_PACKET_ID);
        assert_eq!(packet.stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(packet.version_semantics, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            packet.public_capabilities,
            hala_graph_public_capabilities()
                .iter()
                .map(|capability| (*capability).to_owned())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            packet.internal_validation_only_capabilities,
            hala_graph_internal_validation_capabilities()
                .iter()
                .map(|capability| (*capability).to_owned())
                .collect::<Vec<_>>()
        );
        assert_eq!(
            packet.asset_paths.len(),
            hala_graph_frozen_asset_paths().len()
        );
        assert_eq!(
            packet.asset_paths[0],
            hala_graph_frozen_asset_path(name).unwrap()
        );
        assert_eq!(
            packet.asset_paths[1],
            hala_graph_frozen_asset_path("template_bundle").unwrap()
        );
        assert_eq!(
            packet.asset_paths[2],
            hala_graph_frozen_asset_path("public_samples").unwrap()
        );
        assert_eq!(
            packet.asset_paths[3],
            hala_graph_frozen_asset_path("acceptance_manifest").unwrap()
        );
        assert!(packet
            .asset_paths
            .iter()
            .all(|path| { hala_graph_frozen_asset_paths().contains(&path.as_str()) }));
        assert_eq!(
            packet.template_bundle_asset_path,
            hala_graph_frozen_asset_path("template_bundle").unwrap()
        );
        assert_eq!(
            packet.public_sample_bundle_asset_path,
            hala_graph_frozen_asset_path("public_samples").unwrap()
        );
        assert_eq!(
            packet.acceptance_manifest_asset_path,
            hala_graph_frozen_asset_path("acceptance_manifest").unwrap()
        );
        assert_eq!(
            packet.table_contract_asset_path,
            hala_graph_frozen_asset_path("table_contracts").unwrap()
        );
        assert_eq!(
            packet.hardware_plan_asset_path,
            hala_graph_frozen_asset_path("hardware_plans").unwrap()
        );
        assert_eq!(
            packet.workspace_entry_id,
            "workspace_entry.graph.foundation"
        );
        assert_eq!(
            packet.integration_targets,
            vec![
                "desktop_shell.workspace".to_owned(),
                "task_scheduler".to_owned(),
                "project_space".to_owned(),
            ]
        );
        assert_eq!(
            packet.hardware_evaluation_lanes,
            vec![
                "avx2_graph_traversal_and_aggregation".to_owned(),
                "avx512_sparse_batch_processing".to_owned(),
                "gpu_pagerank_and_centrality".to_owned(),
            ]
        );
        assert_eq!(packet.capability_contracts.len(), 7);
        assert_eq!(packet.capability_commitments.len(), 8);
        assert_eq!(packet.workflows_served.len(), 4);
        assert_eq!(packet.stage_deliverables.len(), 8);
        assert_eq!(packet.bridge_plans.len(), 3);
        assert_eq!(packet.promotion_rules.len(), 3);
        assert_eq!(packet.route_contracts.len(), 3);
        assert_eq!(packet.formal_objects.len(), 8);
        assert_eq!(packet.asset_index.len(), 8);
        assert_eq!(packet.stage_checklist.len(), 4);
        assert_eq!(packet.formal_asset_return_paths.len(), 6);
        assert_eq!(
            packet.shared_foundation_alignment.runtime_error_model,
            "hala.core.foundation.DiagnosticRecord"
        );
        assert_eq!(
            packet
                .external_bridge_policy
                .core_storage_and_path_chain_stays_in_house,
            "Graph storage, CSR and CSC compression, replay application, and path task objects remain first-party implementations."
        );
        assert_eq!(packet.diagnostics.len(), 1);
        assert!(packet.formal_objects.iter().all(|object| {
            !object.object_id.is_empty()
                && !object.artifact_kind.is_empty()
                && !object.integration_targets.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&object.asset_path.as_str())
        }));
        assert!(packet.stage_checklist.iter().all(|checklist| {
            !checklist.checklist_id.is_empty()
                && !checklist.area.is_empty()
                && !checklist.objective.is_empty()
                && !checklist.deliverables.is_empty()
                && !checklist.completion_signal.is_empty()
                && !checklist.owner_workflows.is_empty()
                && !checklist.evidence_assets.is_empty()
                && checklist
                    .evidence_assets
                    .iter()
                    .all(|asset| HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&asset.as_str()))
        }));
        assert_eq!(
            packet.stage_checklist[0].checklist_id,
            "freeze.object_semantics"
        );
        assert_eq!(packet.stage_checklist[0].status, "frozen");
        assert!(packet.stage_checklist[0]
            .deliverables
            .iter()
            .any(|deliverable| deliverable == "graph_object_warehouse"));
        assert_eq!(
            packet.stage_checklist[3].checklist_id,
            "freeze.integration_and_return_paths"
        );
        assert!(packet.stage_checklist[3]
            .deliverables
            .iter()
            .any(|deliverable| deliverable == "formal_asset_return_paths"));
        assert!(packet
            .formal_objects
            .iter()
            .any(|object| object.object_id == "flow-benchmark-transport-replayed-v1"));
        assert!(packet.asset_index.iter().any(|entry| {
            entry.object_id == "dynamic-replay-transport-v1"
                && entry.artifact_kind == "dynamic_replay_set"
                && entry.asset_path == "rsrc/hala-graph/assets/transport_dynamic_replay.json"
                && entry.public
        }));
        assert!(packet
            .formal_asset_return_paths
            .iter()
            .any(|path| path.return_id == "transport_replay_archive_return"));
    }

    fn assert_graph_foundation_governance_sections_load() {
        let contracts = hala_graph_capability_contracts().unwrap();
        let commitments = hala_graph_capability_commitments().unwrap();
        let workflows = hala_graph_workflows_served().unwrap();
        let deliverables = hala_graph_stage_deliverables().unwrap();
        let checklist = hala_graph_stage_checklist().unwrap();
        let bridge_plans = hala_graph_bridge_plans().unwrap();
        let promotion_rules = hala_graph_promotion_rules().unwrap();
        let routes = hala_graph_workspace_routes().unwrap();
        let module_relationships = hala_graph_module_relationships().unwrap();
        let alignment = hala_graph_shared_foundation_alignment().unwrap();
        let bridge_policy = hala_graph_external_bridge_policy().unwrap();

        assert_eq!(contracts.len(), 7);
        assert!(contracts.iter().any(|contract| {
            contract.capability == "csr_csc_compression"
                && contract.object_type == "csr_csc"
                && contract.state == "frozen_semantics"
        }));

        assert_eq!(commitments.len(), 8);
        assert!(commitments.iter().any(|commitment| {
            commitment.capability_id == "path_analysis_task_commitment"
                && commitment
                    .covered_capabilities
                    .contains(&"multi_source_shortest_path".to_owned())
                && commitment
                    .served_workflows
                    .contains(&"path_and_flow_problem_solving".to_owned())
        }));

        assert_eq!(workflows.len(), 4);
        assert!(workflows.iter().any(|workflow| {
            workflow.id == "community_and_structure_diagnostics"
                && workflow
                    .entrypoints
                    .contains(&"community_discovery_report".to_owned())
        }));

        assert_eq!(deliverables.len(), 8);
        assert!(deliverables.iter().any(|deliverable| {
            deliverable.deliverable_id == "graph_hardware_plan_bundle"
                && deliverable.category == "hardware"
                && deliverable.stage == HALA_GRAPH_FOUNDATION_STAGE
        }));

        assert_eq!(checklist.len(), 4);
        assert!(checklist.iter().any(|item| {
            item.checklist_id == "freeze.integration_and_return_paths"
                && item
                    .deliverables
                    .contains(&"formal_asset_return_paths".to_owned())
        }));

        assert_eq!(bridge_plans.len(), 3);
        assert!(bridge_plans.iter().any(|plan| {
            plan.bridge_id == "networkx_format_compat_reference"
                && plan.validation_reference == "knowledge_graph_warehouse_freeze_sample"
        }));

        assert_eq!(promotion_rules.len(), 3);
        assert!(promotion_rules.iter().any(|rule| {
            rule.capability_id == "path_analysis_task_sheet"
                && rule.target_stage == "first_usable_capability"
        }));

        assert_eq!(routes.len(), 3);
        assert!(routes.iter().any(|route| {
            route.route_id == "graph_task_scheduler_route"
                && route.target == "task_scheduler"
                && route
                    .required_objects
                    .contains(&"path-task-transport-replayed-v1".to_owned())
        }));

        assert_eq!(module_relationships.len(), 4);
        assert_eq!(
            module_relationships
                .get("runtime_error_model")
                .unwrap()
                .role,
            "shared_foundation"
        );
        assert_eq!(
            alignment.array_tensor_sparse_container,
            "CSR and CSC descriptors are serialized as shared sparse container layouts"
        );
        assert_eq!(
            bridge_policy.replacement_plan_required,
            "External bridge usage must carry an in-repo exit plan before first usable capability promotion."
        );
    }

    fn assert_graph_hardware_plan_bundle_loads(name: &str) {
        let bundle = hala_graph_frozen_hardware_plan_bundle(name).unwrap();

        assert_eq!(bundle.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(bundle.stage, "base_freeze");
        assert_eq!(bundle.bundle_id, HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID);
        assert_eq!(bundle.plans.len(), 3);
        assert!(bundle.diagnostics.is_empty());
        assert_eq!(
            bundle.plans[0].lane_id,
            "avx2_graph_traversal_and_aggregation"
        );
        assert_eq!(bundle.plans[1].lane_id, "avx512_sparse_batch_processing");
        assert_eq!(bundle.plans[2].lane_id, "gpu_pagerank_and_centrality");
        assert!(bundle
            .plans
            .iter()
            .all(|plan| !plan.scheduler_lane.is_empty()
                && !plan.acceleration_path.is_empty()
                && !plan.stable_fallback.is_empty()
                && !plan.promotion_gate.is_empty()
                && !plan.diagnostics.is_empty()));
    }

    fn assert_graph_hardware_plan_helpers_load() {
        let bundle = hala_graph_hardware_plan_bundle().unwrap();
        let plans = hala_graph_hardware_plans().unwrap();
        let avx512 = hala_graph_hardware_plan("avx512_sparse_batch_processing").unwrap();

        assert_eq!(bundle.bundle_id, HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID);
        assert_eq!(plans.len(), 3);
        assert_eq!(plans[0].lane_id, "avx2_graph_traversal_and_aggregation");
        assert_eq!(plans[1].lane_id, "avx512_sparse_batch_processing");
        assert_eq!(plans[2].lane_id, "gpu_pagerank_and_centrality");
        assert_eq!(avx512.target_capability, "avx512_sparse_batch_lane_eval");
        assert_eq!(avx512.target_stage, "performance_convergence");
        assert_eq!(avx512.scheduler_lane, "graph.foundation.cpu.avx512");
        assert!(avx512
            .acceleration_path
            .contains("scalar and AVX2 paths already satisfy frozen replay"));
        assert!(avx512
            .stable_fallback
            .contains("degrade to AVX2 when available"));
        assert!(avx512
            .promotion_gate
            .contains("must raise sparse batch throughput on supported hosts"));
        assert!(!avx512.diagnostics.is_empty());
    }

    fn assert_graph_table_contract_bundle_loads(name: &str) {
        let bundle = hala_graph_frozen_table_contract_bundle(name).unwrap();

        assert_eq!(bundle.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(bundle.stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(bundle.bundle_id, HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID);
        assert_eq!(bundle.contracts.len(), 6);
        assert!(bundle.diagnostics.is_empty());
        assert_eq!(
            bundle.contracts[0].contract_id,
            "knowledge_graph_node_table_parquet"
        );
        assert_eq!(
            bundle.contracts[5].contract_id,
            "community_network_edge_table_parquet"
        );
        assert!(bundle.contracts.iter().all(|contract| {
            !contract.display_name.is_empty()
                && !contract.scenario.is_empty()
                && (contract.table_role == "node_table" || contract.table_role == "edge_table")
                && contract.storage_format == "parquet"
                && contract.schema_version > 0
                && contract.metadata_version > 0
                && !contract.object_ids.is_empty()
                && !contract.key_columns.is_empty()
                && !contract.required_consumers.is_empty()
                && !contract.fields.is_empty()
                && !contract.diagnostics.is_empty()
        }));
        let transport_edge = bundle
            .contracts
            .iter()
            .find(|contract| contract.contract_id == "transport_graph_edge_table_parquet")
            .unwrap();
        assert_eq!(
            transport_edge.object_ids,
            vec![
                "graph-warehouse-transport-base-v1".to_owned(),
                "graph-warehouse-transport-replayed-v1".to_owned(),
            ]
        );
        assert_eq!(
            transport_edge.key_columns,
            vec!["src".to_owned(), "dst".to_owned(), "time_begin".to_owned()]
        );
    }

    fn assert_graph_table_contract_helpers_load() {
        let bundle = hala_graph_table_contract_bundle().unwrap();
        let contracts = hala_graph_table_contracts().unwrap();
        let transport_edge =
            hala_graph_table_contract("transport_graph_edge_table_parquet").unwrap();
        let transport_base =
            hala_graph_table_contracts_for_warehouse("graph-warehouse-transport-base-v1").unwrap();
        let missing = hala_graph_table_contracts_for_warehouse("missing-warehouse").unwrap();

        assert_eq!(bundle.bundle_id, HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID);
        assert_eq!(bundle.contracts.len(), contracts.len());
        assert_eq!(contracts.len(), 6);
        assert_eq!(
            transport_edge.contract_id,
            "transport_graph_edge_table_parquet"
        );
        assert_eq!(transport_edge.table_role, "edge_table");
        assert_eq!(
            transport_edge.key_columns,
            vec!["src".to_owned(), "dst".to_owned(), "time_begin".to_owned()]
        );
        assert_eq!(transport_base.len(), 2);
        assert!(transport_base.iter().any(|contract| {
            contract.contract_id == "transport_graph_node_table_parquet"
                && contract.table_role == "node_table"
        }));
        assert!(transport_base.iter().any(|contract| {
            contract.contract_id == "transport_graph_edge_table_parquet"
                && contract.table_role == "edge_table"
        }));
        assert!(hala_graph_table_contracts_ready_for_warehouse(
            "graph-warehouse-transport-base-v1"
        )
        .unwrap());
        assert!(hala_graph_table_contracts_ready_for_warehouse(
            "graph-warehouse-transport-replayed-v1"
        )
        .unwrap());
        assert!(missing.is_empty());
        assert!(!hala_graph_table_contracts_ready_for_warehouse("missing-warehouse").unwrap());
    }

    fn assert_graph_formal_asset_return_paths_load() {
        let return_paths = hala_graph_formal_asset_return_paths().unwrap();
        let transport_replay = return_paths
            .iter()
            .find(|path| path.return_id == "transport_replay_archive_return")
            .unwrap();
        let transport_path = return_paths
            .iter()
            .find(|path| path.return_id == "transport_path_task_return")
            .unwrap();

        assert_eq!(return_paths.len(), 6);
        assert!(return_paths.iter().all(|path| {
            !path.return_id.is_empty()
                && !path.source_object_id.is_empty()
                && !path.target_object_id.is_empty()
                && !path.target_asset_path.is_empty()
                && !path.artifact_kind.is_empty()
                && !path.workflow_lane.is_empty()
                && !path.summary.is_empty()
                && path.require_lineage
                && path.require_diagnostics
                && !path.integration_targets.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&path.target_asset_path.as_str())
        }));
        assert_eq!(
            transport_replay.source_object_id,
            "graph-warehouse-transport-base-v1"
        );
        assert_eq!(
            transport_replay.target_object_id,
            "dynamic-replay-transport-v1"
        );
        assert_eq!(
            transport_replay.target_asset_path,
            "rsrc/hala-graph/assets/transport_dynamic_replay.json"
        );
        assert_eq!(transport_replay.artifact_kind, "dynamic_replay_set");
        assert_eq!(
            transport_path.source_object_id,
            "graph-warehouse-transport-replayed-v1"
        );
        assert_eq!(
            transport_path.target_object_id,
            "path-task-transport-replayed-v1"
        );
        assert_eq!(
            transport_path.target_asset_path,
            "rsrc/hala-graph/assets/transport_path_task.json"
        );
        assert_eq!(transport_path.artifact_kind, "path_analysis_task_sheet");
        assert_eq!(
            transport_path.workflow_lane,
            "path_and_flow_problem_solving"
        );
    }

    fn graph_archive_root() -> std::path::PathBuf {
        let stamp = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        std::env::temp_dir().join(format!(
            "hala-graph-archive-{}-{}",
            std::process::id(),
            stamp
        ))
    }

    fn assert_graph_template_assets_load() {
        let templates = hala_graph_template_assets().unwrap();

        assert_eq!(templates.len(), 3);
        assert_eq!(templates[0].template_id, "knowledge_graph_import_template");
        assert_eq!(
            templates[0].asset_path,
            "rsrc/hala-graph/assets/knowledge_graph_template.json"
        );
        assert_eq!(templates[1].template_id, "transport_replay_path_template");
        assert_eq!(
            templates[1].asset_path,
            "rsrc/hala-graph/assets/transport_replay_template.json"
        );
        assert_eq!(templates[2].template_id, "community_report_template");
        assert_eq!(
            templates[2].asset_path,
            "rsrc/hala-graph/assets/community_report_template.json"
        );
        assert!(templates.iter().all(|template| {
            !template.display_name.is_empty()
                && !template.scenario.is_empty()
                && !template.workflow_lane.is_empty()
                && !template.primary_object_id.is_empty()
                && !template.required_objects.is_empty()
                && template.public
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&template.asset_path.as_str())
        }));
    }

    fn assert_graph_template_asset_helpers_load() {
        let templates = hala_graph_template_assets().unwrap();
        let template = hala_graph_template_asset("transport_replay_path_template").unwrap();

        assert_eq!(templates.len(), 3);
        assert_eq!(template.template_id, "transport_replay_path_template");
        assert_eq!(template.workflow_lane, "path_and_flow_problem_solving");
        assert_eq!(
            template.asset_path,
            "rsrc/hala-graph/assets/transport_replay_template.json"
        );
        assert!(template
            .required_objects
            .contains(&"graph-warehouse-transport-base-v1".to_owned()));
    }

    fn assert_graph_public_sample_bundle_loads(name: &str) {
        let bundle = hala_graph_frozen_public_sample_bundle(name).unwrap();

        assert_eq!(bundle.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(bundle.stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(bundle.bundle_id, HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID);
        assert_eq!(bundle.deliverable_id, "graph_public_sample_bundle");
        assert_eq!(
            bundle.integration_targets,
            vec![
                "desktop_shell.workspace".to_owned(),
                "task_scheduler".to_owned(),
                "project_space".to_owned(),
            ]
        );
        assert_eq!(bundle.samples.len(), 3);
        assert_eq!(bundle.diagnostics.len(), 1);
        assert_eq!(bundle.samples[0].sample_id, "knowledge_graph_public_sample");
        assert_eq!(
            bundle.samples[1].sample_id,
            "transport_replay_chain_public_sample"
        );
        assert_eq!(
            bundle.samples[2].sample_id,
            "community_report_public_sample"
        );
        assert!(bundle.samples.iter().all(|sample| {
            sample.public
                && !sample.display_name.is_empty()
                && !sample.scenario.is_empty()
                && !sample.workflow_lanes.is_empty()
                && !sample.object_ids.is_empty()
                && !sample.package_kinds.is_empty()
                && !sample.integration_targets.is_empty()
                && !sample.diagnostics.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&sample.asset_path.as_str())
        }));
        assert_eq!(
            bundle.samples[1].asset_path,
            "rsrc/hala-graph/assets/transport_flow_benchmark.json"
        );
        assert!(bundle.samples[1]
            .object_ids
            .contains(&"flow-benchmark-transport-replayed-v1".to_owned()));
        assert!(bundle.samples[1]
            .package_kinds
            .contains(&HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND.to_owned()));
    }

    fn assert_graph_public_sample_helpers_load() {
        let bundle = hala_graph_public_sample_bundle().unwrap();
        let samples = hala_graph_public_sample_packages().unwrap();
        let transport =
            hala_graph_public_sample_package("transport_replay_chain_public_sample").unwrap();

        assert_eq!(bundle.bundle_id, HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID);
        assert_eq!(samples.len(), 3);
        assert_eq!(samples[0].sample_id, "knowledge_graph_public_sample");
        assert_eq!(samples[1].sample_id, "transport_replay_chain_public_sample");
        assert_eq!(samples[2].sample_id, "community_report_public_sample");
        assert_eq!(
            transport.asset_path,
            "rsrc/hala-graph/assets/transport_flow_benchmark.json"
        );
        assert!(transport
            .package_kinds
            .contains(&HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND.to_owned()));
        assert!(transport
            .object_ids
            .contains(&"flow-benchmark-transport-replayed-v1".to_owned()));
    }

    fn assert_graph_acceptance_manifest_loads(name: &str) {
        let manifest = hala_graph_frozen_acceptance_manifest(name).unwrap();

        assert_eq!(manifest.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(manifest.stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(manifest.manifest_id, HALA_GRAPH_ACCEPTANCE_MANIFEST_ID);
        assert_eq!(manifest.deliverable_id, "graph_acceptance_manifest");
        assert_eq!(
            manifest.dimensions,
            vec![
                "graph_result_correctness".to_owned(),
                "graph_scale_expandability".to_owned(),
                "memory_footprint_and_compression_efficiency".to_owned(),
            ]
        );
        assert_eq!(manifest.thresholds.len(), 5);
        assert_eq!(manifest.thresholds.get("correctness_floor"), Some(&0.999));
        assert_eq!(manifest.cases.len(), 3);
        assert_eq!(manifest.diagnostics.len(), 1);
        assert_eq!(
            manifest.cases[0].case_id,
            "knowledge_graph_warehouse_freeze_sample"
        );
        assert_eq!(manifest.cases[1].case_id, "transport_replay_path_chain");
        assert_eq!(
            manifest.cases[2].case_id,
            "community_report_bridge_baseline"
        );
        assert!(manifest.cases.iter().all(|case| {
            case.public
                && case.stage == HALA_GRAPH_FOUNDATION_STAGE
                && !case.scenario.is_empty()
                && !case.required_objects.is_empty()
                && !case.workflow_lanes.is_empty()
                && !case.thresholds.is_empty()
                && !case.evidence.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&case.asset_path.as_str())
        }));
        assert_eq!(
            manifest.cases[1].asset_path,
            "rsrc/hala-graph/assets/transport_flow_benchmark.json"
        );
        assert!(manifest.cases[1]
            .required_objects
            .contains(&"flow-benchmark-transport-replayed-v1".to_owned()));
        assert_eq!(
            manifest.cases[1].thresholds.get("min_compression_ratio"),
            Some(&2.5)
        );
    }

    fn assert_graph_template_bundle_loads(name: &str) {
        let bundle = hala_graph_frozen_template_bundle(name).unwrap();

        assert_eq!(bundle.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(bundle.stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(bundle.bundle_id, HALA_GRAPH_TEMPLATE_BUNDLE_ID);
        assert_eq!(bundle.deliverable_id, "graph_template_bundle");
        assert_eq!(
            bundle.integration_targets,
            vec![
                "desktop_shell.workspace".to_owned(),
                "task_scheduler".to_owned(),
                "project_space".to_owned(),
            ]
        );
        assert_eq!(bundle.templates.len(), 3);
        assert_eq!(bundle.diagnostics.len(), 1);
        assert_eq!(
            bundle.templates[0].template_id,
            "knowledge_graph_import_template"
        );
        assert_eq!(
            bundle.templates[1].template_id,
            "transport_replay_path_template"
        );
        assert_eq!(bundle.templates[2].template_id, "community_report_template");
        assert!(bundle.templates.iter().all(|template| {
            !template.display_name.is_empty()
                && !template.workflow_lane.is_empty()
                && !template.primary_object_id.is_empty()
                && !template.required_objects.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&template.asset_path.as_str())
        }));
    }

    fn assert_graph_flow_benchmark_loads(
        name: &str,
        expected_path: &str,
        expected_source_object_id: &str,
        expected_object_id: &str,
        expected_algorithm: &str,
        expected_max_flow: f64,
        expected_min_cut: f64,
        expected_augment_count: usize,
    ) {
        let benchmark = hala_graph_frozen_flow_benchmark(name).unwrap();

        assert_eq!(benchmark.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            benchmark.metadata.object_kind,
            HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND
        );
        assert_eq!(benchmark.formal_asset_path, expected_path);
        assert_eq!(benchmark.source_object_id, expected_source_object_id);
        assert_eq!(benchmark.metadata.object_id, expected_object_id);
        assert_eq!(benchmark.algorithm, expected_algorithm);
        assert_eq!(benchmark.max_flow_value, expected_max_flow);
        assert_eq!(benchmark.min_cut_value, expected_min_cut);
        assert_eq!(benchmark.augment_count, expected_augment_count);
        assert_eq!(benchmark.source_node, 0);
        assert_eq!(benchmark.sink_node, 4);
        assert_eq!(benchmark.benchmark_group, "graph_path_stable_chain");
        assert_eq!(benchmark.execution_chain.len(), 5);
        assert_eq!(benchmark.execution_chain[0], "warehouse_loaded");
        assert_eq!(benchmark.execution_chain[4], "min_cut_completed");
        assert_eq!(benchmark.source_partition_nodes, vec![0, 1, 2]);
        assert_eq!(benchmark.sink_partition_nodes, vec![3, 4]);
        assert_eq!(benchmark.status, "ok");
        assert!(!benchmark.workflow_lanes.is_empty());
        assert!(!benchmark.diagnostics.is_empty());
        assert!(!benchmark.version_trace.is_empty());
        assert_eq!(
            benchmark.formal_asset_path,
            hala_graph_frozen_asset_path(name).unwrap()
        );
    }

    #[test]
    fn test_frozen_asset_registry() {
        assert_eq!(
            hala_graph_frozen_asset("foundation_packet"),
            Some(HALA_GRAPH_FOUNDATION_JSON)
        );
        assert_eq!(
            hala_graph_frozen_asset_path("foundation_packet"),
            Some("rsrc/hala-graph/assets/graph_foundation_freeze.json")
        );
        assert_eq!(
            hala_graph_frozen_asset("community_report"),
            Some(HALA_GRAPH_COMMUNITY_REPORT_JSON)
        );
        assert_eq!(
            hala_graph_frozen_asset_path("community_report"),
            Some("rsrc/hala-graph/assets/community_report.json")
        );
        assert!(hala_graph_frozen_asset("missing_asset").is_none());
        assert!(hala_graph_frozen_asset_path("missing_asset").is_none());
    }

    #[test]
    fn test_frozen_asset_paths_stay_aligned_with_registry_order() {
        assert_eq!(
            hala_graph_frozen_asset_names().len(),
            hala_graph_frozen_asset_paths().len()
        );
        assert_eq!(
            hala_graph_frozen_asset_paths()[0],
            "rsrc/hala-graph/assets/graph_foundation_freeze.json"
        );
        assert_eq!(
            hala_graph_frozen_asset_paths()[16],
            "rsrc/hala-graph/assets/community_report.json"
        );
        for (name, path) in hala_graph_frozen_asset_names()
            .iter()
            .zip(hala_graph_frozen_asset_paths().iter())
        {
            assert_eq!(hala_graph_frozen_asset_path(name), Some(*path));
            assert!(hala_graph_frozen_asset(name).is_some());
        }
    }

    #[test]
    fn test_foundation_json_includes_stage_checklist_and_return_paths() {
        assert!(HALA_GRAPH_FOUNDATION_JSON.contains("\"stage_checklist\""));
        assert!(HALA_GRAPH_FOUNDATION_JSON.contains("\"formal_asset_return_paths\""));
        assert!(HALA_GRAPH_FOUNDATION_JSON.contains("\"transport_replay_archive_return\""));
    }

    #[test]
    fn test_foundation_capability_helpers_match_frozen_packet() {
        assert_eq!(HALA_GRAPH_FOUNDATION_PACKET_ID, "P1-GRAPH-FOUNDATION-001");
        assert_eq!(HALA_GRAPH_FOUNDATION_STAGE, "base_freeze");
        assert_eq!(HALA_GRAPH_FOUNDATION_VERSION, "graph.foundation.v1");
        assert_eq!(hala_graph_frozen_asset_names().len(), 17);
        assert_eq!(hala_graph_public_capabilities().len(), 8);
        assert_eq!(hala_graph_internal_validation_capabilities().len(), 5);
        assert_eq!(hala_graph_pending_first_usable_promotions().len(), 2);

        for capability in hala_graph_public_capabilities() {
            assert!(HALA_GRAPH_FOUNDATION_JSON.contains(capability));
        }
        for capability in hala_graph_internal_validation_capabilities() {
            assert!(HALA_GRAPH_FOUNDATION_JSON.contains(capability));
        }
        for capability in hala_graph_pending_first_usable_promotions() {
            assert!(HALA_GRAPH_FOUNDATION_JSON.contains(capability));
        }
    }

    #[test]
    fn test_foundation_readiness_report_tracks_first_usable_stage() {
        let report = hala_graph_foundation_readiness_report();
        assert_eq!(report.packet_id, HALA_GRAPH_FOUNDATION_PACKET_ID);
        assert_eq!(report.current_stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(report.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert!(report.foundation_packet_ready);
        assert!(report.acceptance_manifest_ready);
        assert!(report.template_bundle_ready);
        assert!(report.public_sample_bundle_ready);
        assert!(report.table_contract_bundle_ready);
        assert!(report.hardware_plan_bundle_ready);
        assert!(report.public_capabilities_ready);
        assert!(report.internal_validation_capabilities_ready);
        assert!(report.first_usable_promotion_ready);
        assert_eq!(report.public_capability_count, 8);
        assert_eq!(report.internal_validation_capability_count, 5);
        assert_eq!(report.pending_first_usable_promotion_count, 2);
        assert_eq!(
            report.archive_asset_count,
            HALA_GRAPH_FROZEN_ASSET_NAMES.len()
        );
        assert!(report.passed);
    }

    #[test]
    fn test_first_usable_readiness_report_loads_with_blocker_state() {
        let report = hala_graph_first_usable_readiness_report().unwrap();

        assert_eq!(report.packet_id, HALA_GRAPH_FOUNDATION_PACKET_ID);
        assert_eq!(report.current_stage, HALA_GRAPH_FOUNDATION_STAGE);
        assert_eq!(report.target_stage, HALA_GRAPH_FIRST_USABLE_TARGET_STAGE);
        assert_eq!(
            report.target_stage_focus,
            HALA_GRAPH_FIRST_USABLE_TARGET_FOCUS
        );
        assert_eq!(report.status, "ready");
        assert!(report.ready);
        assert!(report.foundation_ready);
        assert!(report.acceptance_all_passed);
        assert_eq!(report.public_capability_count, 8);
        assert_eq!(report.internal_validation_capability_count, 5);
        assert_eq!(
            report.pending_promotion_ids,
            vec![
                "csr_csc_compression".to_owned(),
                "path_analysis_task_sheet".to_owned()
            ]
        );
        assert!(report.blocking_bridge_ids.is_empty());
        assert!(report.missing_delivery_categories.is_empty());
        assert!(report.blocking_reasons.is_empty());
        assert!(!report.target_stage_focus.is_empty());
        assert!(report.deliverable_count > 0);
        assert!(report.integration_target_count > 0);
        assert!(report.hardware_lane_count > 0);
    }

    #[test]
    fn test_first_usable_promotion_gates_materialize_transport_and_interop_metrics() {
        let gates = hala_graph_first_usable_promotion_gates().unwrap();

        assert_eq!(gates.len(), 2);
        assert_eq!(gates[0].capability_id, "csr_csc_compression");
        assert_eq!(gates[0].status, "ready");
        assert!(gates[0].ready);
        assert!(gates[0].metrics["correctness_floor"] >= 0.999);
        assert_eq!(gates[0].metrics["interop_graphml_ready"], 1.0);
        assert_eq!(gates[0].metrics["interop_gexf_ready"], 1.0);
        assert!(gates[0].metrics["projected_compression_ratio"] >= 2.5);
        assert!(gates[0].metrics["sample_compression_ratio"] > 0.0);
        assert_eq!(gates[0].metrics["flow_benchmark_ready"], 1.0);
        assert_eq!(
            gates[0].summary,
            "GraphML and GEXF interop stay green and the projected CSR/CSC compression ratio clears the first usable gate."
        );

        assert_eq!(gates[1].capability_id, "path_analysis_task_sheet");
        assert_eq!(gates[1].status, "ready");
        assert!(gates[1].ready);
        assert_eq!(gates[1].metrics["stable_counter_ready"], 1.0);
        assert_eq!(gates[1].metrics["execution_chain_ready"], 1.0);
        assert_eq!(gates[1].metrics["target_distance_ready"], 1.0);
        assert_eq!(gates[1].metrics["table_contract_ready"], 1.0);
        assert_eq!(
            gates[1].summary,
            "Path-task diagnostics, lineage, counters, and execution-chain checkpoints remain stable across the replayed transport sample."
        );
    }

    #[test]
    fn test_graph_foundation_packet_frozen_asset_loads_with_typed_loader() {
        assert_graph_foundation_packet_loads("foundation_packet");
    }

    #[test]
    fn test_graph_foundation_packet_loader_rejects_non_packet_asset() {
        let error = hala_graph_frozen_foundation_packet("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_FOUNDATION_PACKET_WORKSPACE_KIND
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_foundation_packet_loader_reports_missing_asset() {
        let error = hala_graph_frozen_foundation_packet("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_warehouse_frozen_assets_load_with_typed_loader() {
        assert_graph_warehouse_loads(
            "knowledge_graph_warehouse",
            "rsrc/hala-graph/assets/knowledge_graph_warehouse.json",
            "graph-warehouse-knowledge-v1",
            "knowledge_graph_warehouse",
            "knowledge_entity_relations",
            6,
            7,
        );
        assert_graph_warehouse_loads(
            "transport_graph_warehouse",
            "rsrc/hala-graph/assets/transport_graph_warehouse.json",
            "graph-warehouse-transport-base-v1",
            "transport_graph_warehouse_base",
            "transport_network",
            5,
            6,
        );
        assert_graph_warehouse_loads(
            "transport_replayed_graph_warehouse",
            "rsrc/hala-graph/assets/transport_replayed_graph_warehouse.json",
            "graph-warehouse-transport-replayed-v1",
            "transport_graph_warehouse_replayed",
            "transport_network_replay",
            5,
            7,
        );
        assert_graph_warehouse_loads(
            "community_network_warehouse",
            "rsrc/hala-graph/assets/community_network_warehouse.json",
            "graph-warehouse-community-v1",
            "community_network_warehouse",
            "community_network_mining",
            8,
            9,
        );
    }

    #[test]
    fn test_graph_warehouse_loader_rejects_non_warehouse_asset() {
        let error = hala_graph_frozen_warehouse("transport_dynamic_replay").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "transport_dynamic_replay"
                && expected == HALA_GRAPH_WAREHOUSE_OBJECT_KIND
                && actual == "dynamic_replay_set"
        ));
    }

    #[test]
    fn test_graph_warehouse_loader_reports_missing_asset() {
        let error = hala_graph_frozen_warehouse("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_warehouse_compression_snapshot_exposes_sparse_metrics() {
        let warehouse = hala_graph_frozen_warehouse("transport_replayed_graph_warehouse").unwrap();
        let snapshot = hala_graph_warehouse_compression_snapshot(&warehouse).unwrap();

        assert!(snapshot.compression_ratio > 0.0);
        assert!(snapshot.bytes_per_active_edge > 0.0);
    }

    #[test]
    fn test_graph_warehouse_interop_payloads_export_frozen_samples() {
        let transport = hala_graph_frozen_warehouse("transport_replayed_graph_warehouse").unwrap();
        let knowledge = hala_graph_frozen_warehouse("knowledge_graph_warehouse").unwrap();

        let graphml = hala_graph_graphml_payload(&transport);
        let gexf = hala_graph_gexf_payload(&knowledge);

        assert!(graphml.contains("<graphml "));
        assert!(graphml.contains("attr.name=\"weight\""));
        assert!(graphml.contains("key=\"e_weight\">6</data>"));
        assert_eq!(
            graphml.matches("<node ").count(),
            hala_graph_active_node_count(&transport)
        );
        assert_eq!(
            graphml.matches("<edge ").count(),
            hala_graph_active_edge_count(&transport)
        );

        assert!(gexf.contains("<gexf "));
        assert!(gexf.contains("label=\"HaLa\""));
        assert!(gexf.contains("weight=\"1\""));
        assert_eq!(
            gexf.matches("<node ").count(),
            hala_graph_active_node_count(&knowledge)
        );
        assert_eq!(
            gexf.matches("<edge ").count(),
            hala_graph_active_edge_count(&knowledge)
        );
    }

    #[test]
    fn test_graph_dynamic_replay_frozen_assets_load_with_typed_loader() {
        assert_graph_dynamic_replay_loads(
            "transport_dynamic_replay",
            "rsrc/hala-graph/assets/transport_dynamic_replay.json",
            "graph-warehouse-transport-base-v1",
            "graph-warehouse-transport-replayed-v1",
            5,
            2,
            1,
            1,
        );
    }

    #[test]
    fn test_graph_dynamic_replay_loader_rejects_non_replay_asset() {
        let error = hala_graph_frozen_dynamic_replay("transport_path_task").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "transport_path_task"
                && expected == HALA_GRAPH_DYNAMIC_REPLAY_OBJECT_KIND
                && actual == "path_analysis_task_sheet"
        ));
    }

    #[test]
    fn test_graph_dynamic_replay_loader_reports_missing_asset() {
        let error = hala_graph_frozen_dynamic_replay("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_dynamic_replay_materialization_matches_frozen_replayed_warehouse() {
        let base = hala_graph_frozen_warehouse("transport_graph_warehouse").unwrap();
        let replay = hala_graph_frozen_dynamic_replay("transport_dynamic_replay").unwrap();
        let expected = hala_graph_frozen_warehouse("transport_replayed_graph_warehouse").unwrap();

        let materialized = hala_graph_materialize_dynamic_replay(&base, &replay).unwrap();
        let comparison = hala_graph_compare_warehouses(&materialized, &expected);

        assert_eq!(
            materialized.metadata.object_id,
            "graph-warehouse-transport-replayed-v1"
        );
        assert!(comparison.same_direction);
        assert!(comparison.same_node_count);
        assert!(comparison.same_edge_count);
        assert!(comparison.weight_l1_delta <= 1.0e-12);
    }

    #[test]
    fn test_graph_dynamic_replay_materialization_rejects_mismatched_base_warehouse() {
        let wrong_base = hala_graph_frozen_warehouse("knowledge_graph_warehouse").unwrap();
        let replay = hala_graph_frozen_dynamic_replay("transport_dynamic_replay").unwrap();
        let error = hala_graph_materialize_dynamic_replay(&wrong_base, &replay).unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
                if name == "dynamic-replay-transport-v1"
                    && reason.contains("replay expects base object `graph-warehouse-transport-base-v1`")
        ));
    }

    #[test]
    fn test_graph_path_task_frozen_assets_load_with_typed_loader() {
        assert_graph_path_task_loads(
            "transport_path_task",
            "rsrc/hala-graph/assets/transport_path_task.json",
            "graph-warehouse-transport-replayed-v1",
            "path-task-transport-replayed-v1",
            "multi_source_dijkstra",
            &[0, 1],
            4,
            4,
        );
    }

    #[test]
    fn test_graph_path_task_loader_rejects_non_path_task_asset() {
        let error = hala_graph_frozen_path_task("transport_flow_benchmark").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "transport_flow_benchmark"
                && expected == HALA_GRAPH_PATH_TASK_OBJECT_KIND
                && actual == "flow_benchmark_hook"
        ));
    }

    #[test]
    fn test_graph_path_task_loader_reports_missing_asset() {
        let error = hala_graph_frozen_path_task("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_flow_benchmark_frozen_assets_load_with_typed_loader() {
        assert_graph_flow_benchmark_loads(
            "transport_flow_benchmark",
            "rsrc/hala-graph/assets/transport_flow_benchmark.json",
            "graph-warehouse-transport-replayed-v1",
            "flow-benchmark-transport-replayed-v1",
            "edmonds_karp",
            8.0,
            8.0,
            2,
        );
    }

    #[test]
    fn test_graph_flow_benchmark_loader_rejects_non_benchmark_asset() {
        let error = hala_graph_frozen_flow_benchmark("transport_path_task").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "transport_path_task"
                && expected == HALA_GRAPH_FLOW_BENCHMARK_OBJECT_KIND
                && actual == "path_analysis_task_sheet"
        ));
    }

    #[test]
    fn test_graph_flow_benchmark_loader_reports_missing_asset() {
        let error = hala_graph_frozen_flow_benchmark("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_community_report_frozen_assets_load_with_typed_loader() {
        assert_graph_community_report_loads(
            "community_report",
            "rsrc/hala-graph/assets/community_report.json",
            "graph-warehouse-community-v1",
            "community-report-network-v1",
            "label_propagation",
            3,
            3,
        );
    }

    #[test]
    fn test_graph_community_report_loader_rejects_non_report_asset() {
        let error = hala_graph_frozen_community_report("community_network_warehouse").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_network_warehouse"
                && expected == HALA_GRAPH_COMMUNITY_REPORT_OBJECT_KIND
                && actual == "graph_object_warehouse"
        ));
    }

    #[test]
    fn test_graph_community_report_loader_reports_missing_asset() {
        let error = hala_graph_frozen_community_report("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_template_bundle_frozen_assets_load_with_typed_loader() {
        assert_graph_template_bundle_loads("template_bundle");
    }

    #[test]
    fn test_graph_acceptance_manifest_frozen_assets_load_with_typed_loader() {
        assert_graph_acceptance_manifest_loads("acceptance_manifest");
    }

    #[test]
    fn test_graph_acceptance_manifest_loader_rejects_non_manifest_asset() {
        let error = hala_graph_frozen_acceptance_manifest("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_ACCEPTANCE_MANIFEST_ID
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_acceptance_manifest_loader_reports_missing_asset() {
        let error = hala_graph_frozen_acceptance_manifest("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_template_bundle_loader_rejects_non_bundle_asset() {
        let error = hala_graph_frozen_template_bundle("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_TEMPLATE_BUNDLE_ID
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_template_bundle_loader_reports_missing_asset() {
        let error = hala_graph_frozen_template_bundle("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_public_sample_bundle_frozen_assets_load_with_typed_loader() {
        assert_graph_public_sample_bundle_loads("public_samples");
    }

    #[test]
    fn test_graph_public_sample_helpers_load() {
        assert_graph_public_sample_helpers_load();
    }

    #[test]
    fn test_graph_table_contract_bundle_frozen_assets_load_with_typed_loader() {
        assert_graph_table_contract_bundle_loads("table_contracts");
    }

    #[test]
    fn test_graph_table_contract_helpers_load_with_validation() {
        assert_graph_table_contract_helpers_load();
    }

    #[test]
    fn test_graph_table_contract_bundle_loader_rejects_non_bundle_asset() {
        let error = hala_graph_frozen_table_contract_bundle("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_TABLE_CONTRACT_BUNDLE_ID
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_table_contract_bundle_loader_reports_missing_asset() {
        let error = hala_graph_frozen_table_contract_bundle("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_table_contract_reports_missing_contract_id() {
        let error = hala_graph_table_contract("missing-table-contract").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
                if name == "table_contracts"
                    && reason.contains("unknown graph table contract `missing-table-contract`")
        ));
    }

    #[test]
    fn test_graph_public_sample_bundle_loader_rejects_non_bundle_asset() {
        let error = hala_graph_frozen_public_sample_bundle("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_PUBLIC_SAMPLE_BUNDLE_ID
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_public_sample_bundle_loader_reports_missing_asset() {
        let error = hala_graph_frozen_public_sample_bundle("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_public_sample_package_reports_missing_sample_id() {
        let error = hala_graph_public_sample_package("missing-public-sample").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
            if name == "public_samples"
                && reason.contains("unknown public graph sample package `missing-public-sample`")
        ));
    }

    #[test]
    fn test_graph_template_asset_reports_missing_template_id() {
        let error = hala_graph_template_asset("missing-template-asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
            if name == "template_bundle"
                && reason.contains("unknown graph template asset `missing-template-asset`")
        ));
    }

    #[test]
    fn test_graph_hardware_plan_bundle_frozen_assets_load_with_typed_loader() {
        assert_graph_hardware_plan_bundle_loads("hardware_plans");
    }

    #[test]
    fn test_graph_hardware_plan_bundle_loader_rejects_non_bundle_asset() {
        let error = hala_graph_frozen_hardware_plan_bundle("community_report").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::TypeMismatch {
                ref name,
                expected,
                ref actual,
            } if name == "community_report"
                && expected == HALA_GRAPH_HARDWARE_PLAN_BUNDLE_ID
                && actual == "community_discovery_report"
        ));
    }

    #[test]
    fn test_graph_hardware_plan_bundle_loader_reports_missing_asset() {
        let error = hala_graph_frozen_hardware_plan_bundle("missing_asset").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::NotFound(ref name) if name == "missing_asset"
        ));
    }

    #[test]
    fn test_graph_hardware_plan_helpers_load_with_validation() {
        assert_graph_hardware_plan_helpers_load();
    }

    #[test]
    fn test_graph_hardware_plan_helper_reports_missing_lane_id() {
        let error = hala_graph_hardware_plan("missing-hardware-lane").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
            if name == "hardware_plans"
                && reason.contains("unknown graph hardware evaluation lane `missing-hardware-lane`")
        ));
    }

    #[test]
    fn test_graph_formal_asset_return_paths_load_with_validation() {
        assert_graph_formal_asset_return_paths_load();
    }

    #[test]
    fn test_graph_workspace_route_lookup_helpers_match_workspace_projection() {
        let route = hala_graph_workspace_route("graph_task_scheduler_route").unwrap();
        let target_routes = hala_graph_workspace_routes_for_target("task_scheduler").unwrap();
        let object_routes =
            hala_graph_workspace_routes_for_object("path-task-transport-replayed-v1").unwrap();
        let workflow_routes =
            hala_graph_workspace_routes_for_workflow("path_and_flow_problem_solving").unwrap();
        let record =
            hala_graph_workspace_route_workspace_record("graph_task_scheduler_route").unwrap();
        let records = hala_graph_workspace_route_workspace_records().unwrap();

        assert_eq!(route.target, "task_scheduler");
        assert_eq!(route.scheduler_lane, "graph.foundation.scheduler");
        assert!(route.public);
        assert!(target_routes
            .iter()
            .any(|item| item.route_id == route.route_id));
        assert!(object_routes
            .iter()
            .any(|item| item.route_id == route.route_id));
        assert!(workflow_routes
            .iter()
            .any(|item| item.route_id == route.route_id));
        assert_eq!(record.artifact_kind, "graph_workspace_route");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("route_id").and_then(Value::as_str),
            Some("graph_task_scheduler_route")
        );
        assert_eq!(
            record.payload.get("target").and_then(Value::as_str),
            Some("task_scheduler")
        );
        assert!(records.contains(&record));
    }

    #[test]
    fn test_graph_formal_asset_return_path_lookup_helpers_match_workspace_projection() {
        let return_path =
            hala_graph_formal_asset_return_path("transport_path_task_return").unwrap();
        let target_path = hala_graph_formal_asset_return_path_for_target_object(
            "path-task-transport-replayed-v1",
        )
        .unwrap();
        let source_paths = hala_graph_formal_asset_return_paths_for_source_object(
            "graph-warehouse-transport-replayed-v1",
        )
        .unwrap();
        let workflow_paths =
            hala_graph_formal_asset_return_paths_for_workflow("path_and_flow_problem_solving")
                .unwrap();
        let record =
            hala_graph_formal_asset_return_path_workspace_record("transport_path_task_return")
                .unwrap();
        let records = hala_graph_formal_asset_return_path_workspace_records().unwrap();

        assert_eq!(return_path, target_path);
        assert_eq!(
            return_path.target_asset_path,
            "rsrc/hala-graph/assets/transport_path_task.json"
        );
        assert_eq!(return_path.artifact_kind, "path_analysis_task_sheet");
        assert!(source_paths
            .iter()
            .any(|item| item.return_id == "transport_path_task_return"));
        assert!(workflow_paths
            .iter()
            .any(|item| item.return_id == "transport_path_task_return"));
        assert_eq!(record.artifact_kind, "graph_formal_asset_return_path");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("return_id").and_then(Value::as_str),
            Some("transport_path_task_return")
        );
        assert_eq!(
            record.payload.get("workflow_lane").and_then(Value::as_str),
            Some("path_and_flow_problem_solving")
        );
        assert!(records.contains(&record));
    }

    #[test]
    fn test_graph_template_assets_load_with_validation() {
        assert_graph_template_assets_load();
    }

    #[test]
    fn test_graph_template_asset_helpers_load() {
        assert_graph_template_asset_helpers_load();
    }

    #[test]
    fn test_graph_foundation_governance_helpers_load_with_validation() {
        assert_graph_foundation_governance_sections_load();
    }

    #[test]
    fn test_graph_public_sample_assets_follow_frozen_asset_index() {
        let assets = hala_graph_public_sample_assets().unwrap();

        assert_eq!(assets.len(), 8);
        assert!(assets.iter().all(|entry| {
            entry.public
                && !entry.object_id.is_empty()
                && !entry.artifact_kind.is_empty()
                && !entry.asset_path.is_empty()
                && HALA_GRAPH_FROZEN_ASSET_PATHS.contains(&entry.asset_path.as_str())
        }));
        assert!(assets.iter().any(|entry| {
            entry.object_id == "community-report-network-v1"
                && entry.artifact_kind == "community_discovery_report"
        }));
    }

    #[test]
    fn test_graph_public_sample_workspace_records_materialize_formal_object_chain() {
        let records =
            hala_graph_public_sample_workspace_records("transport_replay_chain_public_sample")
                .unwrap();

        assert_eq!(records.len(), 6);
        assert_eq!(records[0].artifact_kind, "graph_public_sample_package");
        assert_eq!(records[0].version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            records[1]
                .payload
                .get("metadata")
                .and_then(Value::as_object)
                .and_then(|metadata| metadata.get("object_id"))
                .and_then(Value::as_str),
            Some("graph-warehouse-transport-base-v1")
        );
        assert!(records.iter().any(|record| {
            record.artifact_kind == "dynamic_replay_set"
                && record
                    .payload
                    .get("metadata")
                    .and_then(Value::as_object)
                    .and_then(|metadata| metadata.get("object_id"))
                    .and_then(Value::as_str)
                    == Some("dynamic-replay-transport-v1")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "flow_benchmark_hook"
                && record
                    .payload
                    .get("metadata")
                    .and_then(Value::as_object)
                    .and_then(|metadata| metadata.get("object_id"))
                    .and_then(Value::as_str)
                    == Some("flow-benchmark-transport-replayed-v1")
        }));
    }

    #[test]
    fn test_graph_public_sample_package_workspace_record_helpers_match_materialization() {
        let record = hala_graph_public_sample_package_workspace_record(
            "transport_replay_chain_public_sample",
        )
        .unwrap();
        let records = hala_graph_public_sample_package_workspace_records().unwrap();
        let materialized =
            hala_graph_public_sample_workspace_records("transport_replay_chain_public_sample")
                .unwrap();

        assert_eq!(record.artifact_kind, "graph_public_sample_package");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("sample_id").and_then(Value::as_str),
            Some("transport_replay_chain_public_sample")
        );
        assert!(records.contains(&record));
        assert_eq!(materialized[0], record);
    }

    #[test]
    fn test_graph_template_asset_workspace_record_helpers_match_projection() {
        let record =
            hala_graph_template_asset_workspace_record("transport_replay_path_template").unwrap();
        let records = hala_graph_template_asset_workspace_records().unwrap();

        assert_eq!(record.artifact_kind, "graph_template_asset");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("template_id").and_then(Value::as_str),
            Some("transport_replay_path_template")
        );
        assert_eq!(
            record.payload.get("workflow_lane").and_then(Value::as_str),
            Some("path_and_flow_problem_solving")
        );
        assert!(records.contains(&record));
    }

    #[test]
    fn test_graph_table_contract_workspace_record_helpers_match_contract_projection() {
        let record =
            hala_graph_table_contract_workspace_record("transport_graph_edge_table_parquet")
                .unwrap();
        let records = hala_graph_table_contract_workspace_records().unwrap();

        assert_eq!(record.artifact_kind, "graph_table_contract");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("contract_id").and_then(Value::as_str),
            Some("transport_graph_edge_table_parquet")
        );
        assert_eq!(
            record.payload.get("table_role").and_then(Value::as_str),
            Some("edge_table")
        );
        assert!(records.contains(&record));
    }

    #[test]
    fn test_graph_first_usable_workspace_records_materialize_readiness_and_gates() {
        let records = hala_graph_first_usable_workspace_records().unwrap();

        assert_eq!(
            records.len(),
            2 + hala_graph_first_usable_promotion_gates().unwrap().len()
        );
        assert_eq!(records[0].artifact_kind, "graph_freeze_readiness_report");
        assert_eq!(records[0].version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            records[0].payload.get("packet_id").and_then(Value::as_str),
            Some(HALA_GRAPH_FOUNDATION_PACKET_ID)
        );
        assert_eq!(
            records[1]
                .payload
                .get("target_stage")
                .and_then(Value::as_str),
            Some(HALA_GRAPH_FIRST_USABLE_TARGET_STAGE)
        );
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_first_usable_promotion_gate"
                && record.payload.get("capability_id").and_then(Value::as_str)
                    == Some("csr_csc_compression")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_first_usable_promotion_gate"
                && record.payload.get("capability_id").and_then(Value::as_str)
                    == Some("path_analysis_task_sheet")
        }));
    }

    #[test]
    fn test_graph_first_usable_record_helpers_match_aggregate_materialization() {
        let records = hala_graph_first_usable_workspace_records().unwrap();
        let freeze_record = hala_graph_foundation_readiness_workspace_record();
        let readiness_record = hala_graph_first_usable_readiness_workspace_record().unwrap();
        let compression_gate_record =
            hala_graph_first_usable_promotion_gate_workspace_record("csr_csc_compression").unwrap();
        let path_gate_record =
            hala_graph_first_usable_promotion_gate_workspace_record("path_analysis_task_sheet")
                .unwrap();

        assert_eq!(records[0], freeze_record);
        assert_eq!(records[1], readiness_record);
        assert!(records.contains(&compression_gate_record));
        assert!(records.contains(&path_gate_record));
    }

    #[test]
    fn test_graph_hardware_plan_workspace_record_helpers_match_lane_projection() {
        let record =
            hala_graph_hardware_plan_workspace_record("avx512_sparse_batch_processing").unwrap();
        let records = hala_graph_hardware_plan_workspace_records().unwrap();

        assert_eq!(record.artifact_kind, "graph_hardware_plan");
        assert_eq!(record.version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert_eq!(
            record.payload.get("lane_id").and_then(Value::as_str),
            Some("avx512_sparse_batch_processing")
        );
        assert_eq!(
            record
                .payload
                .get("target_capability")
                .and_then(Value::as_str),
            Some("avx512_sparse_batch_lane_eval")
        );
        assert!(records.contains(&record));
    }

    #[test]
    fn test_graph_first_usable_promotion_gate_lookup_returns_single_capability() {
        let gate = hala_graph_first_usable_promotion_gate("csr_csc_compression").unwrap();

        assert_eq!(gate.capability_id, "csr_csc_compression");
        assert_eq!(gate.status, "ready");
        assert!(gate.ready);
        assert_eq!(gate.metrics.get("interop_graphml_ready"), Some(&1.0));
        assert_eq!(gate.metrics.get("interop_gexf_ready"), Some(&1.0));
    }

    #[test]
    fn test_graph_first_usable_promotion_gate_lookup_rejects_unknown_capability() {
        let error = hala_graph_first_usable_promotion_gate("missing_capability").unwrap_err();

        assert!(matches!(
            error,
            GraphFrozenAssetError::Validation { ref name, ref reason }
                if name == "foundation_packet"
                    && reason.contains("unknown first usable graph promotion gate `missing_capability`")
        ));
    }

    #[test]
    fn test_graph_builtin_workspace_records_cover_frozen_registry() {
        let records = hala_graph_builtin_workspace_records().unwrap();

        assert_eq!(
            records.len(),
            hala_graph_frozen_asset_names().len()
                + hala_graph_table_contracts().unwrap().len()
                + hala_graph_public_sample_packages().unwrap().len()
                + hala_graph_hardware_plans().unwrap().len()
                + hala_graph_workspace_routes().unwrap().len()
                + hala_graph_formal_asset_return_paths().unwrap().len()
                + hala_graph_first_usable_workspace_records().unwrap().len()
        );
        assert_eq!(records[0].artifact_kind, "graph_foundation_packet");
        assert_eq!(records[0].version_tag, HALA_GRAPH_FOUNDATION_VERSION);
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_freeze_readiness_report"
                && record.payload.get("passed").and_then(Value::as_bool) == Some(true)
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_first_usable_readiness_report"
                && record.payload.get("ready").and_then(Value::as_bool) == Some(true)
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "community_discovery_report"
                && record
                    .payload
                    .get("metadata")
                    .and_then(Value::as_object)
                    .and_then(|metadata| metadata.get("object_id"))
                    .and_then(Value::as_str)
                    == Some("community-report-network-v1")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_public_sample_package"
                && record.payload.get("sample_id").and_then(Value::as_str)
                    == Some("transport_replay_chain_public_sample")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_table_contract"
                && record.payload.get("contract_id").and_then(Value::as_str)
                    == Some("transport_graph_edge_table_parquet")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_hardware_plan"
                && record.payload.get("lane_id").and_then(Value::as_str)
                    == Some("gpu_pagerank_and_centrality")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_workspace_route"
                && record.payload.get("route_id").and_then(Value::as_str)
                    == Some("graph_task_scheduler_route")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_formal_asset_return_path"
                && record.payload.get("return_id").and_then(Value::as_str)
                    == Some("transport_path_task_return")
        }));
        assert!(records.iter().any(|record| {
            record.artifact_kind == "graph_first_usable_promotion_gate"
                && record.payload.get("capability_id").and_then(Value::as_str)
                    == Some("path_analysis_task_sheet")
        }));
    }

    #[test]
    fn test_graph_archive_and_compare_assets_round_trip_cleanly() {
        let archive_root = graph_archive_root();
        let frozen = hala_graph_frozen_asset_payloads().unwrap();
        let archived = hala_graph_archive_assets(&archive_root).unwrap();

        assert_eq!(archived.len(), hala_graph_frozen_asset_names().len());

        let archived_payloads = hala_graph_load_archived_asset_payloads(&archive_root).unwrap();
        let diff = hala_graph_compare_assets(&frozen, &archived_payloads);

        assert!(diff.added.is_empty());
        assert!(diff.removed.is_empty());
        assert!(diff.changed.is_empty());

        std::fs::remove_dir_all(&archive_root).unwrap();
    }

    #[test]
    fn test_dijkstra_simple() {
        let mut g = Graph::new(4, false);
        g.add_edge(0, 1, 1.0);
        g.add_edge(1, 2, 2.0);
        g.add_edge(0, 2, 5.0);
        g.add_edge(2, 3, 1.0);
        let (dist, _) = dijkstra(&g, 0);
        assert!((dist[0] - 0.0).abs() < 1e-9);
        assert!((dist[1] - 1.0).abs() < 1e-9);
        assert!((dist[2] - 3.0).abs() < 1e-9);
        assert!((dist[3] - 4.0).abs() < 1e-9);
    }

    #[test]
    fn test_bellman_ford_negative() {
        let mut g = Graph::new(3, true);
        g.add_edge(0, 1, 4.0);
        g.add_edge(0, 2, 5.0);
        g.add_edge(2, 1, -3.0);
        let (dist, _) = bellman_ford(&g, 0).unwrap();
        assert!((dist[1] - 2.0).abs() < 1e-9);
    }

    #[test]
    fn test_topological_sort() {
        let mut g = Graph::new(4, true);
        g.add_edge(0, 1, 1.0);
        g.add_edge(0, 2, 1.0);
        g.add_edge(1, 3, 1.0);
        g.add_edge(2, 3, 1.0);
        let order = topological_sort(&g).unwrap();
        assert_eq!(order[0], 0);
        assert_eq!(order[3], 3);
    }

    #[test]
    fn test_bipartite() {
        let mut g = Graph::new(4, false);
        g.add_edge(0, 1, 1.0);
        g.add_edge(2, 3, 1.0);
        g.add_edge(0, 3, 1.0);
        assert!(is_bipartite(&g));

        // Triangle is not bipartite
        let mut g2 = Graph::new(3, false);
        g2.add_edge(0, 1, 1.0);
        g2.add_edge(1, 2, 1.0);
        g2.add_edge(2, 0, 1.0);
        assert!(!is_bipartite(&g2));
    }

    #[test]
    fn test_kruskal_prim() {
        let mut g = Graph::new(4, false);
        g.add_edge(0, 1, 1.0);
        g.add_edge(1, 2, 2.0);
        g.add_edge(2, 3, 3.0);
        g.add_edge(0, 3, 4.0);
        let (kw, _) = kruskal(&g);
        let (pw, _) = prim(&g);
        assert!((kw - 6.0).abs() < 1e-9);
        assert!((pw - 6.0).abs() < 1e-9);
    }

    #[test]
    fn test_max_flow() {
        let mut g = Graph::new(4, true);
        g.add_edge(0, 1, 10.0);
        g.add_edge(0, 2, 10.0);
        g.add_edge(1, 3, 10.0);
        g.add_edge(2, 3, 10.0);
        g.add_edge(1, 2, 5.0);
        let flow = max_flow_edmonds_karp(&g, 0, 3);
        assert!((flow - 20.0).abs() < 1e-9);
    }

    #[test]
    fn test_pagerank_convergence() {
        let mut g = Graph::new(3, true);
        g.add_edge(0, 1, 1.0);
        g.add_edge(1, 2, 1.0);
        g.add_edge(2, 0, 1.0);
        let pr = pagerank(&g, 0.85, 100, 1e-8);
        // Symmetric cycle: all ranks should be equal
        assert!((pr[0] - pr[1]).abs() < 1e-6);
        assert!((pr[1] - pr[2]).abs() < 1e-6);
    }

    #[test]
    fn test_scc() {
        let mut g = Graph::new(4, true);
        g.add_edge(0, 1, 1.0);
        g.add_edge(1, 0, 1.0);
        g.add_edge(2, 3, 1.0);
        g.add_edge(3, 2, 1.0);
        let sccs = strongly_connected_components(&g);
        assert_eq!(sccs.len(), 2);
    }
}
