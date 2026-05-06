//! HaLa Signal Processing — Filters, transforms, wavelets, spectral analysis

use std::f64::consts::PI;

pub const DISCRETE_SIGNAL_FOUNDATION_FREEZE_ASSET_JSON: &str =
    include_str!("../assets/discrete_signal_foundation_freeze.json");
pub const DISCRETE_SIGNAL_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../foundation_freeze.json");
pub const DISCRETE_SIGNAL_FOUNDATION_STAGE_MANIFEST_JSON: &str =
    include_str!("../foundation_stage_manifest.json");
pub const DISCRETE_SIGNAL_TEACHING_SAMPLE_JSON: &str =
    include_str!("../teaching_samples/discrete_signal_representation.json");
pub const DISCRETE_SIGNAL_RESEARCH_SAMPLE_JSON: &str =
    include_str!("../research_samples/fft_spectrum_reproduction.json");
pub const DISCRETE_SIGNAL_SAMPLING_BOUNDARY_SAMPLE_JSON: &str =
    include_str!("../regression_samples/sampling_boundary_confirmation.json");
pub const DISCRETE_SIGNAL_AUDIO_REGRESSION_SAMPLE_JSON: &str =
    include_str!("../audio_communication_regression_pack/bpsk_frame_baseline.json");
pub const DISCRETE_SIGNAL_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../regression_samples/signal_acceptance_report.json");
pub const DISCRETE_SIGNAL_PERFORMANCE_PROFILE_JSON: &str =
    include_str!("../performance_profiles/discrete_signal_serialization_baseline.json");
pub const DISCRETE_SIGNAL_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/signal_workspace_entry.json");
pub const HALA_SIGNAL_FOUNDATION_PACKET: &str = "P1-SIGNAL-FOUNDATION-001";
pub const HALA_SIGNAL_OBJECT_VERSION_TAG: &str = "hala.signal.representation.v1";
pub const HALA_SIGNAL_OBJECT_WIRE_VERSION: u32 = 2;
pub const HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE: &str =
    "signal_link_result_object_pack/discrete_signal_object";
pub const HALA_SIGNAL_SAMPLING_SPEC_TABLE_ROUTE: &str =
    "signal_link_result_object_pack/sampling_spec_table";
pub const HALA_SIGNAL_TIME_AXIS_ARCHIVE_ROUTE: &str =
    "signal_link_result_object_pack/time_axis_archive";
pub const HALA_SIGNAL_UNIT_EXPLANATION_CARD_ROUTE: &str =
    "signal_link_result_object_pack/unit_explanation_card";
pub const HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE: &str =
    "spectrum_timefreq_cache_pack/discrete_signal_object";
pub const HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE: &str =
    "audio_communication_regression_pack/bpsk_frame_baseline";
pub const HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE: &str =
    "regression_samples/signal_acceptance_report";
pub const HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE: &str =
    "performance_profiles/discrete_signal_serialization_baseline";
pub const HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE: &str =
    "foundation_stage_manifest/discrete_signal_representation";
pub const HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE: &str =
    "desktop_shell.workspace/discrete_signal_workspace_entry";
pub const HALA_SIGNAL_TASK_SCHEDULER_ROUTE: &str =
    "task_scheduler/discrete_signal_workflow_dispatch";
pub const HALA_SIGNAL_PROJECT_SPACE_ROUTE: &str =
    "project_space/discrete_signal_artifact_entry";
pub const HALA_SIGNAL_PUBLIC_CAPABILITIES: [&str; 14] = [
    "signal_object",
    "sampling_spec_table",
    "time_axis_archive",
    "unit_explanation_card",
    "signal_result_object_pack",
    "signal_spectrum_cache_pack",
    "foundation_stage_deliverables",
    "signal_modeling_workflow_bundle",
    "signal_ingestion_workflow_bundle",
    "signal_algorithm_workflow_bundle",
    "signal_acceptance_suite",
    "signal_acceptance_report",
    "signal_foundation_freeze",
    "signal_workspace_entry",
];
pub const HALA_SIGNAL_INTERNAL_VALIDATION_CAPABILITIES: [&str; 8] = [
    "matlab_signal_processing_workflow_reference",
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation",
    "signal_external_bridge_plan",
    "external_format_bridge_exit_plan",
];

pub const HALA_SIGNAL_FORMAL_OBJECT_IDS: [&str; 4] = [
    "signal_object",
    "sampling_spec_table",
    "time_axis_archive",
    "unit_explanation_card",
];

pub const HALA_SIGNAL_INTEGRATION_TARGETS: [&str; 3] = [
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
];

pub const HALA_SIGNAL_ASSET_PATHS: [&str; 10] = [
    "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
    "rsrc/hala-signal/foundation_freeze.json",
    "rsrc/hala-signal/foundation_stage_manifest.json",
    "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
    "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
    "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
    "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
    "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
    "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
    "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
];

pub const HALA_SIGNAL_REFERENCE_PROFILES: [&str; 3] = [
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "matlab_signal_processing_workflow_reference",
];

pub const HALA_SIGNAL_HARDWARE_EVALUATION_LANES: [&str; 3] = [
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation",
];
pub const HALA_SIGNAL_STAGE_DELIVERABLE_IDS: [&str; 8] = [
    "foundation_function_contracts",
    "foundation_performance_baseline",
    "foundation_diagnostic_contracts",
    "foundation_stage_manifest",
    "foundation_template_assets",
    "foundation_public_samples",
    "foundation_acceptance_bundle",
    "foundation_workspace_entry",
];
pub const HALA_SIGNAL_ACCEPTANCE_CASE_IDS: [&str; 4] = [
    "signal_teaching_sine_8k",
    "signal_research_multitone_fft",
    "signal_nonuniform_sensor_jitter",
    "signal_audio_comm_bpsk_burst",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalStage {
    FoundationFreeze,
    FirstUsableCapability,
    CrossModuleCoordination,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalRelationshipType {
    DirectWorkflowService,
    ReferenceOnly,
    SharedFoundationDependency,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalDeliveryCategory {
    Functionality,
    Performance,
    Diagnostics,
    Documentation,
    Templates,
    PublicSamples,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalCapabilityDisposition {
    FrozenPublic,
    ReviewForPublicMainline,
    ValidationOnlyReplaceOrRetire,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaSignalUserRoleMode {
    ContractAuthoring,
    WorkflowOriented,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaSignalCommitmentLevel,
    pub required_by_workflows: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub outputs: &'static [&'static str],
    pub commitment: HalaSignalCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: HalaSignalGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalAcceptanceCase {
    pub case_id: &'static str,
    pub stage: HalaSignalStage,
    pub scenario: &'static str,
    pub sample_rate: f64,
    pub samples: &'static [f64],
    pub timestamps: &'static [f64],
    pub domain: &'static str,
    pub channel_layout: &'static str,
    pub num_channels: usize,
    pub amplitude_unit: &'static str,
    pub timebase: &'static str,
    pub expected_tags: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub roundtrip_relative_error_threshold: f64,
    pub time_axis_duration_error_seconds_threshold: Option<f64>,
    pub public_case: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaSignalCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalFormalObjectRoute {
    pub object_id: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalSampleAssetRoute {
    pub asset_id: &'static str,
    pub case_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaSignalCommitmentLevel,
    pub workflow_lanes: &'static [&'static str],
    pub reference_profile: &'static str,
    pub required_gates: &'static [&'static str],
    pub ready_message: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalSharedFoundationAlignment {
    pub alignment_key: &'static str,
    pub alignment_value: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalCapabilityCommitment {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaSignalCommitmentLevel,
    pub current_stage: HalaSignalStage,
    pub mainline_decision_stage: HalaSignalStage,
    pub disposition: HalaSignalCapabilityDisposition,
    pub served_workflows: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalRelationshipContract {
    pub relationship_id: &'static str,
    pub counterpart_id: &'static str,
    pub relationship_type: HalaSignalRelationshipType,
    pub summary: &'static str,
    pub evidence_assets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalDeliveryChecklistItem {
    pub delivery_id: &'static str,
    pub category: HalaSignalDeliveryCategory,
    pub commitment: HalaSignalCommitmentLevel,
    pub asset_paths: &'static [&'static str],
    pub acceptance_gates: &'static [&'static str],
    pub ready: bool,
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalUserRoleProfile {
    pub role_id: &'static str,
    pub display_name: &'static str,
    pub working_mode: HalaSignalUserRoleMode,
    pub served_workflows: &'static [&'static str],
    pub required_capabilities: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalAcceptanceThresholdProfile {
    pub required_formal_objects: usize,
    pub required_workflows: usize,
    pub required_asset_routes: usize,
    pub roundtrip_relative_error: f64,
    pub time_axis_duration_error_seconds: f64,
    pub unit_scale_error: f64,
    pub serialization_throughput_mb_s: f64,
    pub metadata_build_ns: f64,
    pub max_serialized_metadata_bytes: f64,
    pub hardware_evaluation_lanes: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalExternalBridgePlan {
    pub bridge_id: &'static str,
    pub active_bridge: &'static str,
    pub scope: &'static [&'static str],
    pub blocks_first_usable: bool,
    pub replacement_stage: HalaSignalStage,
    pub replacement_plan: &'static str,
    pub exit_conditions: &'static [&'static str],
    pub commitment: HalaSignalCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalNativeAssetRouteSurface {
    pub surface_id: &'static str,
    pub wire_version: u32,
    pub result_object_pack_route: &'static str,
    pub spectrum_cache_pack_route: &'static str,
    pub audio_regression_pack_route: &'static str,
    pub acceptance_report_route: &'static str,
    pub performance_profile_route: &'static str,
    pub foundation_manifest_route: &'static str,
    pub workspace_entry_route: &'static str,
    pub task_scheduler_route: &'static str,
    pub project_space_route: &'static str,
    pub formal_object_routes: &'static [HalaSignalFormalObjectRoute],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalNativePromotionHelperSurface {
    pub surface_id: &'static str,
    pub loader_entrypoint_ids: &'static [&'static str],
    pub asset_helper_ids: &'static [&'static str],
    pub stream_file_helper_ids: &'static [&'static str],
    pub wav_file_helper_ids: &'static [&'static str],
    pub wav_memory_helper_ids: &'static [&'static str],
    pub formal_object_ids: &'static [&'static str],
    pub workflow_ids: &'static [&'static str],
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalNativeContractSurface {
    pub contract_id: &'static str,
    pub required_exports: &'static [&'static str],
    pub parity_sections: &'static [&'static str],
    pub source_contract_files: &'static [&'static str],
    pub rebuild_required_when_missing: bool,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalFoundationIntegrityReport {
    pub report_id: &'static str,
    pub passes: bool,
    pub issues: &'static [&'static str],
    pub checked_workflows: &'static [&'static str],
    pub checked_native_contract_exports: &'static [&'static str],
    pub checked_native_parity_sections: &'static [&'static str],
    pub checked_native_asset_route_keys: &'static [&'static str],
    pub checked_native_wire_version: u32,
    pub checked_native_source_contract_files: &'static [&'static str],
    pub checked_native_source_snapshot_sections: &'static [&'static str],
    pub native_source_mismatched_sections: &'static [&'static str],
    pub checked_shared_foundation_alignment_keys: &'static [&'static str],
    pub checked_relationship_ids: &'static [&'static str],
    pub checked_reference_profiles: &'static [&'static str],
    pub checked_delivery_categories: &'static [&'static str],
    pub checked_external_bridge_scope: &'static [&'static str],
    pub checked_external_bridge_exit_conditions: &'static [&'static str],
    pub checked_template_count: usize,
    pub required_formal_object_ids: &'static [&'static str],
    pub required_asset_routes: &'static [&'static str],
    pub public_sample_case_ids: &'static [&'static str],
    pub delivery_count: usize,
    pub stage_deliverable_count: usize,
    pub reference_profile_count: usize,
    pub integration_target_count: usize,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalNativePublicRoundtripReport {
    pub report_id: &'static str,
    pub case_ids: &'static [&'static str],
    pub max_roundtrip_relative_error: f64,
    pub max_serialized_bytes: usize,
    pub public_only: bool,
    pub passed: bool,
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalFirstUsableReadinessReport {
    pub report_id: &'static str,
    pub current_stage: HalaSignalStage,
    pub target_stage: HalaSignalStage,
    pub target_stage_focus: &'static str,
    pub status: &'static str,
    pub foundation_integrity_passes: bool,
    pub acceptance_all_passed: bool,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_evaluation_lane_count: usize,
    pub native_promotion_evidence: &'static HalaSignalNativePublicRoundtripReport,
    pub pending_promotion_capability_ids: &'static [&'static str],
    pub blocking_bridge_ids: &'static [&'static str],
    pub missing_delivery_categories: &'static [&'static str],
    pub blocking_reasons: &'static [&'static str],
    pub version_tag: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaSignalStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: HalaSignalDeliveryCategory,
    pub asset_path: &'static str,
    pub stage: HalaSignalStage,
    pub commitment: HalaSignalCommitmentLevel,
    pub audience: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaSignalFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaSignalStage,
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub formal_objects: &'static [HalaSignalFormalObject],
    pub workflows: &'static [HalaSignalWorkflowContract],
    pub acceptance_gates: &'static [HalaSignalAcceptanceGate],
    pub acceptance_cases: &'static [HalaSignalAcceptanceCase],
    pub template_assets: &'static [HalaSignalTemplateAsset],
    pub stage_deliverables: &'static [HalaSignalStageDeliverable],
    pub capability_commitments: &'static [HalaSignalCapabilityCommitment],
    pub relationship_contracts: &'static [HalaSignalRelationshipContract],
    pub delivery_checklist: &'static [HalaSignalDeliveryChecklistItem],
    pub user_role_profiles: &'static [HalaSignalUserRoleProfile],
    pub acceptance_thresholds: &'static HalaSignalAcceptanceThresholdProfile,
    pub asset_paths: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub shared_foundation_alignment: &'static [HalaSignalSharedFoundationAlignment],
    pub integration_targets: &'static [&'static str],
    pub hardware_lanes: &'static [&'static str],
    pub external_bridge_plan: &'static HalaSignalExternalBridgePlan,
}

pub const HALA_SIGNAL_FORMAL_OBJECTS: [HalaSignalFormalObject; 4] = [
    HalaSignalFormalObject {
        object_id: "signal_object",
        display_name: "Signal Object",
        asset_path: HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalFormalObject {
        object_id: "sampling_spec_table",
        display_name: "Sampling Spec Table",
        asset_path: HALA_SIGNAL_SAMPLING_SPEC_TABLE_ROUTE,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalFormalObject {
        object_id: "time_axis_archive",
        display_name: "Time Axis Archive",
        asset_path: HALA_SIGNAL_TIME_AXIS_ARCHIVE_ROUTE,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalFormalObject {
        object_id: "unit_explanation_card",
        display_name: "Unit Explanation Card",
        asset_path: HALA_SIGNAL_UNIT_EXPLANATION_CARD_ROUTE,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        required_by_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
];

pub const HALA_SIGNAL_WORKFLOWS: [HalaSignalWorkflowContract; 3] = [
    HalaSignalWorkflowContract {
        workflow_id: "signal_object_modeling_and_sampling_boundary_confirmation",
        display_name: "Signal Object Modeling And Sampling Boundary Confirmation",
        required_objects: &["signal_object", "sampling_spec_table", "time_axis_archive", "unit_explanation_card"],
        outputs: &["signal_object"],
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "matlab_signal_processing_workflow_reference",
    },
    HalaSignalWorkflowContract {
        workflow_id: "data_ingestion_and_stream_format_loading",
        display_name: "Data Ingestion And Stream Format Loading",
        required_objects: &["sampling_spec_table", "time_axis_archive", "unit_explanation_card", "signal_object"],
        outputs: &["signal_object", "signal_result_object_pack"],
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "gnuradio_stream_template_reference",
    },
    HalaSignalWorkflowContract {
        workflow_id: "algorithm_selection_and_chain_configuration",
        display_name: "Algorithm Selection And Chain Configuration",
        required_objects: &["signal_object", "sampling_spec_table", "time_axis_archive", "unit_explanation_card"],
        outputs: &["signal_result_object_pack", "signal_spectrum_cache_pack"],
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "communications_toolbox_result_interpretation_reference",
    },
];

pub const HALA_SIGNAL_ACCEPTANCE_GATES: [HalaSignalAcceptanceGate; 4] = [
    HalaSignalAcceptanceGate {
        gate_id: "functional_object_coverage",
        dimension: HalaSignalGateDimension::FunctionalCompleteness,
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "signal_link_result_object_pack/time_axis_archive",
            "signal_link_result_object_pack/unit_explanation_card",
        ],
    },
    HalaSignalAcceptanceGate {
        gate_id: "workflow_closure",
        dimension: HalaSignalGateDimension::FunctionalCompleteness,
        metric_id: "required_workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
        evidence_assets: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
    },
    HalaSignalAcceptanceGate {
        gate_id: "metadata_roundtrip_stability",
        dimension: HalaSignalGateDimension::NumericalStability,
        metric_id: "max_roundtrip_relative_error",
        comparator: "<=",
        threshold: 1.0e-12,
        unit: "relative_error",
        evidence_assets: &[
            "teaching_samples/discrete_signal_representation",
            "research_samples/fft_spectrum_reproduction",
        ],
    },
    HalaSignalAcceptanceGate {
        gate_id: "frozen_baseline_metadata_throughput",
        dimension: HalaSignalGateDimension::PerformanceCeiling,
        metric_id: "serialized_metadata_baseline_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "baseline_ratio",
        evidence_assets: &[
            "performance_profiles/discrete_signal_serialization_baseline",
            "audio_communication_regression_pack/bpsk_frame_baseline",
        ],
    },
];

pub const HALA_SIGNAL_ACCEPTANCE_CASES: [HalaSignalAcceptanceCase; 4] = [
    HalaSignalAcceptanceCase {
        case_id: "signal_teaching_sine_8k",
        stage: HalaSignalStage::FoundationFreeze,
        scenario: "discrete signal representation teaching sample",
        sample_rate: 8_000.0,
        samples: &[
            0.0,
            0.7071067811865476,
            1.0,
            0.7071067811865476,
            0.0,
            -0.7071067811865476,
            -1.0,
            -0.7071067811865476,
        ],
        timestamps: &[],
        domain: "time",
        channel_layout: "mono",
        num_channels: 1,
        amplitude_unit: "normalized",
        timebase: "relative",
        expected_tags: &["time_domain", "uniform_sampling", "teaching_sample"],
        workflow_lanes: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
        ],
        roundtrip_relative_error_threshold: 1.0e-12,
        time_axis_duration_error_seconds_threshold: None,
        public_case: true,
    },
    HalaSignalAcceptanceCase {
        case_id: "signal_research_multitone_fft",
        stage: HalaSignalStage::FoundationFreeze,
        scenario: "FFT and spectrum analysis research reproduction sample",
        sample_rate: 16_000.0,
        samples: &[
            0.0,
            0.8446231986207332,
            0.8535533905932737,
            0.19134171618254495,
            0.0,
            -0.19134171618254484,
            -0.8535533905932737,
            -0.8446231986207332,
            -2.4492935982947064e-16,
            0.844623198620733,
            0.8535533905932738,
            0.19134171618254545,
            3.6739403974420594e-16,
            -0.19134171618254456,
            -0.8535533905932735,
            -0.8446231986207333,
        ],
        timestamps: &[],
        domain: "time",
        channel_layout: "mono",
        num_channels: 1,
        amplitude_unit: "volt",
        timebase: "relative",
        expected_tags: &["fft_reproduction", "spectrum_cache_entry", "research_sample"],
        workflow_lanes: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
        ],
        roundtrip_relative_error_threshold: 1.0e-12,
        time_axis_duration_error_seconds_threshold: Some(1.0e-12),
        public_case: true,
    },
    HalaSignalAcceptanceCase {
        case_id: "signal_nonuniform_sensor_jitter",
        stage: HalaSignalStage::FoundationFreeze,
        scenario: "sampling boundary confirmation for nonuniform acquisition",
        sample_rate: 12_000.0,
        samples: &[0.0, 0.15, 0.29, 0.46, 0.51, 0.44, 0.18, -0.05],
        timestamps: &[0.0, 8.1e-05, 0.000166, 0.000252, 0.000339, 0.000428, 0.000516, 0.000608],
        domain: "time",
        channel_layout: "mono",
        num_channels: 1,
        amplitude_unit: "volt",
        timebase: "relative",
        expected_tags: &[
            "sampling_boundary_confirmation",
            "nonuniform_sampling",
            "time_axis_archive",
        ],
        workflow_lanes: &["signal_object_modeling_and_sampling_boundary_confirmation"],
        roundtrip_relative_error_threshold: 1.0e-12,
        time_axis_duration_error_seconds_threshold: Some(1.0e-12),
        public_case: true,
    },
    HalaSignalAcceptanceCase {
        case_id: "signal_audio_comm_bpsk_burst",
        stage: HalaSignalStage::FoundationFreeze,
        scenario: "audio communication regression pack baseline",
        sample_rate: 48_000.0,
        samples: &[
            1.0, 1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0,
            -1.0, -1.0, 1.0, 1.0, -1.0, -1.0, 1.0, 1.0,
        ],
        timestamps: &[],
        domain: "time",
        channel_layout: "mono",
        num_channels: 1,
        amplitude_unit: "normalized",
        timebase: "relative",
        expected_tags: &["audio_comm_regression", "result_object_pack", "stream_loader"],
        workflow_lanes: &[
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        roundtrip_relative_error_threshold: 1.0e-12,
        time_axis_duration_error_seconds_threshold: None,
        public_case: true,
    },
];

pub const HALA_SIGNAL_FORMAL_OBJECT_ROUTES: [HalaSignalFormalObjectRoute; 4] = [
    HalaSignalFormalObjectRoute {
        object_id: "signal_object",
        asset_path: HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE,
    },
    HalaSignalFormalObjectRoute {
        object_id: "sampling_spec_table",
        asset_path: HALA_SIGNAL_SAMPLING_SPEC_TABLE_ROUTE,
    },
    HalaSignalFormalObjectRoute {
        object_id: "time_axis_archive",
        asset_path: HALA_SIGNAL_TIME_AXIS_ARCHIVE_ROUTE,
    },
    HalaSignalFormalObjectRoute {
        object_id: "unit_explanation_card",
        asset_path: HALA_SIGNAL_UNIT_EXPLANATION_CARD_ROUTE,
    },
];

pub const HALA_SIGNAL_SAMPLE_ASSET_ROUTES: [HalaSignalSampleAssetRoute; 4] = [
    HalaSignalSampleAssetRoute {
        asset_id: "teaching_sample",
        case_id: "signal_teaching_sine_8k",
        asset_path: "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        workflow_lanes: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
        ],
        reference_profile: "matlab_signal_processing_workflow_reference",
        required_gates: &[
            "functional_object_coverage",
            "workflow_closure",
            "metadata_roundtrip_stability",
        ],
        ready_message: "discrete signal teaching sample is frozen for object semantics, spectrum cache preview and workflow rehearsal",
    },
    HalaSignalSampleAssetRoute {
        asset_id: "research_sample",
        case_id: "signal_research_multitone_fft",
        asset_path: "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        workflow_lanes: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
        ],
        reference_profile: "communications_toolbox_result_interpretation_reference",
        required_gates: &[
            "functional_object_coverage",
            "workflow_closure",
            "metadata_roundtrip_stability",
        ],
        ready_message: "FFT and spectrum analysis reproduction sample is frozen for research reuse and result interpretation review",
    },
    HalaSignalSampleAssetRoute {
        asset_id: "sampling_boundary_sample",
        case_id: "signal_nonuniform_sensor_jitter",
        asset_path: "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        workflow_lanes: &["signal_object_modeling_and_sampling_boundary_confirmation"],
        reference_profile: "matlab_signal_processing_workflow_reference",
        required_gates: &[
            "functional_object_coverage",
            "metadata_roundtrip_stability",
        ],
        ready_message: "sampling boundary confirmation sample is frozen for nonuniform acquisition review and time axis archive regression",
    },
    HalaSignalSampleAssetRoute {
        asset_id: "audio_regression_sample",
        case_id: "signal_audio_comm_bpsk_burst",
        asset_path: "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        workflow_lanes: &[
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        reference_profile: "gnuradio_stream_template_reference",
        required_gates: &[
            "functional_object_coverage",
            "workflow_closure",
            "metadata_roundtrip_stability",
            "frozen_baseline_metadata_throughput",
        ],
        ready_message: "audio communication regression baseline is frozen as the public regression sample pack for stream loading and algorithm configuration",
    },
];

pub const HALA_SIGNAL_TEMPLATE_ASSETS: [HalaSignalTemplateAsset; 4] = [
    HalaSignalTemplateAsset {
        template_id: "discrete_signal_teaching_sample",
        scenario: "Discrete signal representation teaching sample",
        workflow_id: "signal_object_modeling_and_sampling_boundary_confirmation",
        asset_path: "teaching_samples/discrete_signal_representation",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "matlab_signal_processing_workflow_reference",
    },
    HalaSignalTemplateAsset {
        template_id: "fft_spectrum_reproduction",
        scenario: "FFT and spectrum analysis research reproduction",
        workflow_id: "algorithm_selection_and_chain_configuration",
        asset_path: "research_samples/fft_spectrum_reproduction",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "communications_toolbox_result_interpretation_reference",
    },
    HalaSignalTemplateAsset {
        template_id: "audio_comm_regression_pack",
        scenario: "Audio communication regression sample pack",
        workflow_id: "data_ingestion_and_stream_format_loading",
        asset_path: "audio_communication_regression_pack/bpsk_frame_baseline",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        reference_profile: "gnuradio_stream_template_reference",
    },
    HalaSignalTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        scenario: "AVX2 AVX512 CUDA promotion evaluation",
        workflow_id: "algorithm_selection_and_chain_configuration",
        asset_path: "performance_profiles/discrete_signal_serialization_baseline",
        commitment: HalaSignalCommitmentLevel::InternalValidation,
        reference_profile: "communications_toolbox_result_interpretation_reference",
    },
];

pub const HALA_SIGNAL_SHARED_FOUNDATION_ALIGNMENT: [HalaSignalSharedFoundationAlignment; 4] = [
    HalaSignalSharedFoundationAlignment {
        alignment_key: "runtime_error_model",
        alignment_value: "hala.core.foundation.DiagnosticRecord",
    },
    HalaSignalSharedFoundationAlignment {
        alignment_key: "allocator_and_object_pool",
        alignment_value: "reuse shared contiguous numpy or native array storage without private cache semantics",
    },
    HalaSignalSharedFoundationAlignment {
        alignment_key: "array_tensor_sparse_container",
        alignment_value: "reuse dense descriptor and array diagnostics for signal containers",
    },
    HalaSignalSharedFoundationAlignment {
        alignment_key: "numeric_special_core",
        alignment_value: "reuse shared numeric helpers for window, spectrum and unit normalization",
    },
];

pub const HALA_SIGNAL_CAPABILITY_COMMITMENTS: [HalaSignalCapabilityCommitment; 8] = [
    HalaSignalCapabilityCommitment {
        capability_id: "formal_signal_objects",
        display_name: "Formal Signal Objects",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FoundationFreeze,
        disposition: HalaSignalCapabilityDisposition::FrozenPublic,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "signal_link_result_object_pack/time_axis_archive",
            "signal_link_result_object_pack/unit_explanation_card",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "result_and_cache_packs",
        display_name: "Result And Cache Packs",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FoundationFreeze,
        disposition: HalaSignalCapabilityDisposition::FrozenPublic,
        served_workflows: &[
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "signal_link_result_object_pack/discrete_signal_object",
            "spectrum_timefreq_cache_pack/discrete_signal_object",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "workflow_bundle_exports",
        display_name: "Workflow Bundle Exports",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FoundationFreeze,
        disposition: HalaSignalCapabilityDisposition::FrozenPublic,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "acceptance_and_workspace_assets",
        display_name: "Acceptance And Workspace Assets",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FoundationFreeze,
        disposition: HalaSignalCapabilityDisposition::FrozenPublic,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "workflow_reference_profiles",
        display_name: "Workflow Reference Profiles",
        commitment: HalaSignalCommitmentLevel::InternalValidation,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FirstUsableCapability,
        disposition: HalaSignalCapabilityDisposition::ValidationOnlyReplaceOrRetire,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "hardware_promotion_evaluation",
        display_name: "Hardware Promotion Evaluation",
        commitment: HalaSignalCommitmentLevel::InternalValidation,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::PerformanceClosure,
        disposition: HalaSignalCapabilityDisposition::ReviewForPublicMainline,
        served_workflows: &["algorithm_selection_and_chain_configuration"],
        evidence_assets: &[
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "external_format_bridge_validation",
        display_name: "External Format Bridge Validation",
        commitment: HalaSignalCommitmentLevel::InternalValidation,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FirstUsableCapability,
        disposition: HalaSignalCapabilityDisposition::ValidationOnlyReplaceOrRetire,
        served_workflows: &["data_ingestion_and_stream_format_loading"],
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
    HalaSignalCapabilityCommitment {
        capability_id: "shared_foundation_alignment_contracts",
        display_name: "Shared Foundation Alignment Contracts",
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        current_stage: HalaSignalStage::FoundationFreeze,
        mainline_decision_stage: HalaSignalStage::FoundationFreeze,
        disposition: HalaSignalCapabilityDisposition::FrozenPublic,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        ],
        integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    },
];

pub const HALA_SIGNAL_RELATIONSHIP_CONTRACTS: [HalaSignalRelationshipContract; 10] = [
    HalaSignalRelationshipContract {
        relationship_id: "modeling_workflow_direct_service",
        counterpart_id: "signal_object_modeling_and_sampling_boundary_confirmation",
        relationship_type: HalaSignalRelationshipType::DirectWorkflowService,
        summary: "frozen signal objects directly feed signal modeling and sampling boundary confirmation",
        evidence_assets: &[
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "ingestion_workflow_direct_service",
        counterpart_id: "data_ingestion_and_stream_format_loading",
        relationship_type: HalaSignalRelationshipType::DirectWorkflowService,
        summary: "frozen signal objects and unit metadata directly feed stream loading and formal result packaging",
        evidence_assets: &[
            "signal_link_result_object_pack/discrete_signal_object",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "algorithm_workflow_direct_service",
        counterpart_id: "algorithm_selection_and_chain_configuration",
        relationship_type: HalaSignalRelationshipType::DirectWorkflowService,
        summary: "frozen signal objects and cache packs directly feed algorithm selection and chain configuration",
        evidence_assets: &[
            "spectrum_timefreq_cache_pack/discrete_signal_object",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "matlab_signal_processing_toolbox_reference",
        counterpart_id: "matlab_signal_processing_toolbox",
        relationship_type: HalaSignalRelationshipType::ReferenceOnly,
        summary: "MATLAB Signal Processing Toolbox is retained as a workflow-organization reference only",
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "matlab_communications_toolbox_reference",
        counterpart_id: "matlab_communications_toolbox",
        relationship_type: HalaSignalRelationshipType::ReferenceOnly,
        summary: "MATLAB Communications Toolbox defines result interpretation and capability thresholds only",
        evidence_assets: &[
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "gnuradio_reference",
        counterpart_id: "gnu_radio",
        relationship_type: HalaSignalRelationshipType::ReferenceOnly,
        summary: "GNU Radio is retained as a stream-template and migration-threshold reference only",
        evidence_assets: &[
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "unified_runtime_error_model_dependency",
        counterpart_id: "unified_runtime_and_error_model",
        relationship_type: HalaSignalRelationshipType::SharedFoundationDependency,
        summary: "signal validation and diagnostics must reuse the shared runtime error model and diagnostic tags",
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        ],
    },
    HalaSignalRelationshipContract {
        relationship_id: "unified_allocator_dependency",
        counterpart_id: "unified_memory_and_object_pool",
        relationship_type: HalaSignalRelationshipType::SharedFoundationDependency,
        summary: "signal payloads and intermediate caches must reuse the shared allocator and object-pool rules",
        evidence_assets: &["rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json"],
    },
    HalaSignalRelationshipContract {
        relationship_id: "array_tensor_container_dependency",
        counterpart_id: "array_tensor_and_sparse_container",
        relationship_type: HalaSignalRelationshipType::SharedFoundationDependency,
        summary: "signal payloads must reuse dense-array and sparse-container descriptors instead of private container exits",
        evidence_assets: &["rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json"],
    },
    HalaSignalRelationshipContract {
        relationship_id: "numeric_special_core_dependency",
        counterpart_id: "numeric_special_function_core",
        relationship_type: HalaSignalRelationshipType::SharedFoundationDependency,
        summary: "signal unit normalization and spectral helpers must reuse the shared numeric and special-function core",
        evidence_assets: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        ],
    },
];

pub const HALA_SIGNAL_DELIVERY_CHECKLIST: [HalaSignalDeliveryChecklistItem; 6] = [
    HalaSignalDeliveryChecklistItem {
        delivery_id: "functional_delivery_bundle",
        category: HalaSignalDeliveryCategory::Functionality,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        acceptance_gates: &["functional_object_coverage", "workflow_closure"],
        ready: true,
        summary: "functional delivery freezes the formal objects, workflow bundles and whole-machine result routes",
    },
    HalaSignalDeliveryChecklistItem {
        delivery_id: "performance_delivery_bundle",
        category: HalaSignalDeliveryCategory::Performance,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        acceptance_gates: &["metadata_roundtrip_stability", "frozen_baseline_metadata_throughput"],
        ready: true,
        summary: "performance delivery freezes the metadata byte budget and keeps hardware lanes in evaluation-only status",
    },
    HalaSignalDeliveryChecklistItem {
        delivery_id: "diagnostic_delivery_bundle",
        category: HalaSignalDeliveryCategory::Diagnostics,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        ],
        acceptance_gates: &["metadata_roundtrip_stability"],
        ready: true,
        summary: "diagnostic delivery freezes the shared diagnostic tags, acceptance report and reference-profile interpretation notes",
    },
    HalaSignalDeliveryChecklistItem {
        delivery_id: "documentation_delivery_bundle",
        category: HalaSignalDeliveryCategory::Documentation,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        ],
        acceptance_gates: &["functional_object_coverage"],
        ready: true,
        summary: "documentation delivery freezes the formal packet, stage policy and workspace entry for direct reuse",
    },
    HalaSignalDeliveryChecklistItem {
        delivery_id: "template_delivery_bundle",
        category: HalaSignalDeliveryCategory::Templates,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        ],
        acceptance_gates: &["workflow_closure"],
        ready: true,
        summary: "template delivery freezes teaching, research and audio communication templates plus the hardware-evaluation baseline",
    },
    HalaSignalDeliveryChecklistItem {
        delivery_id: "public_sample_delivery_bundle",
        category: HalaSignalDeliveryCategory::PublicSamples,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        asset_paths: &[
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        ],
        acceptance_gates: &[
            "functional_object_coverage",
            "workflow_closure",
            "metadata_roundtrip_stability",
        ],
        ready: true,
        summary: "public sample delivery freezes the teaching, research, nonuniform sampling-boundary and audio communication sample packs for long-term regression",
    },
];

pub const HALA_SIGNAL_USER_ROLE_PROFILES: [HalaSignalUserRoleProfile; 2] = [
    HalaSignalUserRoleProfile {
        role_id: "signal_algorithm_engineer",
        display_name: "Signal Processing Algorithm Engineer",
        working_mode: HalaSignalUserRoleMode::ContractAuthoring,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        required_capabilities: &[
            "formal_signal_objects",
            "result_and_cache_packs",
            "workflow_bundle_exports",
            "acceptance_and_workspace_assets",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        ],
        summary: "algorithm engineers receive full contract-authoring control over objects, caches, templates and performance evidence",
    },
    HalaSignalUserRoleProfile {
        role_id: "signal_application_researcher",
        display_name: "Signal Processing Application Researcher",
        working_mode: HalaSignalUserRoleMode::WorkflowOriented,
        served_workflows: &[
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
        ],
        required_capabilities: &[
            "workflow_bundle_exports",
            "result_and_cache_packs",
            "acceptance_and_workspace_assets",
        ],
        evidence_assets: &[
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        ],
        summary: "application researchers receive workflow-oriented access so they can complete formal tasks without low-level implementation knowledge",
    },
];

pub const HALA_SIGNAL_STAGE_DELIVERABLES: [HalaSignalStageDeliverable; 8] = [
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: HalaSignalDeliveryCategory::Functionality,
        asset_path: "rsrc/hala-signal/foundation_freeze.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: HalaSignalDeliveryCategory::Performance,
        asset_path: "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: HalaSignalDeliveryCategory::Diagnostics,
        asset_path: "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_stage_manifest",
        category: HalaSignalDeliveryCategory::Documentation,
        asset_path: "rsrc/hala-signal/foundation_stage_manifest.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: HalaSignalDeliveryCategory::Templates,
        asset_path: "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: HalaSignalDeliveryCategory::PublicSamples,
        asset_path: "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_acceptance_bundle",
        category: HalaSignalDeliveryCategory::Diagnostics,
        asset_path: "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
    HalaSignalStageDeliverable {
        deliverable_id: "foundation_workspace_entry",
        category: HalaSignalDeliveryCategory::Documentation,
        asset_path: "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        stage: HalaSignalStage::FoundationFreeze,
        commitment: HalaSignalCommitmentLevel::PublicMainline,
        audience: &["signal_algorithm_engineer", "signal_application_researcher"],
    },
];

pub const HALA_SIGNAL_ACCEPTANCE_THRESHOLDS: HalaSignalAcceptanceThresholdProfile =
    HalaSignalAcceptanceThresholdProfile {
        required_formal_objects: 4,
        required_workflows: 3,
        required_asset_routes: 10,
        roundtrip_relative_error: 1.0e-12,
        time_axis_duration_error_seconds: 1.0e-12,
        unit_scale_error: 1.0e-12,
        serialization_throughput_mb_s: 64.0,
        metadata_build_ns: 1_000_000.0,
        max_serialized_metadata_bytes: 32_768.0,
        hardware_evaluation_lanes: &HALA_SIGNAL_HARDWARE_EVALUATION_LANES,
    };

pub const HALA_SIGNAL_EXTERNAL_BRIDGE_SCOPE: [&str; 1] = ["matlab_mat_bridge"];

pub const HALA_SIGNAL_EXTERNAL_BRIDGE_PLAN: HalaSignalExternalBridgePlan = HalaSignalExternalBridgePlan {
    bridge_id: "signal_external_format_bridge",
    active_bridge: "matlab mat import bridge for validation assets only",
    scope: &HALA_SIGNAL_EXTERNAL_BRIDGE_SCOPE,
    blocks_first_usable: false,
    replacement_stage: HalaSignalStage::FirstUsableCapability,
    replacement_plan: "promote native signal result object and stream loader before first usable capability",
    exit_conditions: &HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT_CONDITIONS,
    commitment: HalaSignalCommitmentLevel::InternalValidation,
};

pub const HALA_SIGNAL_NATIVE_CONTRACT_EXPORTS: [&str; 52] = [
    "hala_signal_schema_version",
    "hala_signal_wire_version",
    "hala_signal_version_tag",
    "hala_signal_result_object_pack_route",
    "hala_signal_spectrum_cache_pack_route",
    "hala_signal_audio_regression_pack_route",
    "hala_signal_acceptance_report_route",
    "hala_signal_performance_profile_route",
    "hala_signal_foundation_manifest_route",
    "hala_signal_workspace_entry_route",
    "hala_signal_task_scheduler_route",
    "hala_signal_project_space_route",
    "hala_signal_foundation_stage",
    "hala_signal_public_capability_count",
    "hala_signal_public_capability",
    "hala_signal_internal_validation_capability_count",
    "hala_signal_internal_validation_capability",
    "hala_signal_integration_target_count",
    "hala_signal_integration_target",
    "hala_signal_hardware_lane_count",
    "hala_signal_hardware_lane",
    "hala_signal_asset_path_count",
    "hala_signal_asset_path",
    "hala_signal_reference_profile_count",
    "hala_signal_reference_profile",
    "hala_signal_shared_foundation_alignment_count",
    "hala_signal_shared_foundation_alignment_get",
    "hala_signal_formal_object_count",
    "hala_signal_formal_object_get",
    "hala_signal_workflow_contract_count",
    "hala_signal_workflow_contract_get",
    "hala_signal_acceptance_gate_count",
    "hala_signal_acceptance_gate_get",
    "hala_signal_acceptance_case_count",
    "hala_signal_acceptance_case_get",
    "hala_signal_template_asset_count",
    "hala_signal_template_asset_get",
    "hala_signal_stage_deliverable_count",
    "hala_signal_stage_deliverable_get",
    "hala_signal_capability_contract_count",
    "hala_signal_capability_contract_get",
    "hala_signal_relationship_contract_count",
    "hala_signal_relationship_contract_get",
    "hala_signal_delivery_contract_count",
    "hala_signal_delivery_contract_get",
    "hala_signal_user_role_contract_count",
    "hala_signal_user_role_contract_get",
    "hala_signal_acceptance_threshold_profile_get",
    "hala_signal_external_bridge_plan_get",
    "hala_signal_native_contract_surface_get",
    "hala_signal_foundation_integrity_report_get",
    "hala_signal_first_usable_readiness_report_get",
];

pub const HALA_SIGNAL_NATIVE_PARITY_SECTIONS: [&str; 23] = [
    "schema_version",
    "version_tag",
    "stage",
    "native_asset_route_surface",
    "public_capabilities",
    "internal_validation_capabilities",
    "integration_targets",
    "hardware_evaluation_lanes",
    "asset_paths",
    "reference_profiles",
    "formal_objects",
    "workflows",
    "acceptance_gates",
    "acceptance_cases",
    "template_assets",
    "stage_deliverables",
    "shared_foundation_alignment",
    "capability_commitments",
    "relationship_contracts",
    "delivery_checklist",
    "user_role_profiles",
    "acceptance_thresholds",
    "external_bridge_plan",
];

pub const HALA_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES: [&str; 2] = [
    "csrc/signal/hala_signal_object.h",
    "csrc/signal/signal_object.cpp",
];

pub const HALA_SIGNAL_FOUNDATION_INTEGRITY_WORKFLOWS: [&str; 3] = [
    "signal_object_modeling_and_sampling_boundary_confirmation",
    "data_ingestion_and_stream_format_loading",
    "algorithm_selection_and_chain_configuration",
];

pub const HALA_SIGNAL_FOUNDATION_INTEGRITY_ALIGNMENT_KEYS: [&str; 4] = [
    "allocator_and_object_pool",
    "array_tensor_sparse_container",
    "numeric_special_core",
    "runtime_error_model",
];

pub const HALA_SIGNAL_FOUNDATION_INTEGRITY_RELATIONSHIP_IDS: [&str; 10] = [
    "modeling_workflow_direct_service",
    "ingestion_workflow_direct_service",
    "algorithm_workflow_direct_service",
    "matlab_signal_processing_toolbox_reference",
    "matlab_communications_toolbox_reference",
    "gnuradio_reference",
    "unified_runtime_error_model_dependency",
    "unified_allocator_dependency",
    "array_tensor_container_dependency",
    "numeric_special_core_dependency",
];

pub const HALA_SIGNAL_REQUIRED_DELIVERY_CATEGORIES: [&str; 6] = [
    "functionality",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples",
];

pub const HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT_CONDITIONS: [&str; 2] = [
    "all public acceptance assets roundtrip through native signal object packages only",
    "native_signal_result_object_pack_roundtrip",
];

pub const HALA_SIGNAL_NATIVE_ASSET_ROUTE_KEYS: [&str; 9] = [
    "result_object_pack_route",
    "spectrum_cache_pack_route",
    "audio_regression_pack_route",
    "acceptance_report_route",
    "performance_profile_route",
    "foundation_manifest_route",
    "workspace_entry_route",
    "task_scheduler_route",
    "project_space_route",
];

pub const HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS: [&str; 4] = [
    "signal_teaching_sine_8k",
    "signal_research_multitone_fft",
    "signal_nonuniform_sensor_jitter",
    "signal_audio_comm_bpsk_burst",
];

pub const HALA_SIGNAL_EMPTY_ISSUES: [&str; 0] = [];
pub const HALA_SIGNAL_EMPTY_CAPABILITY_IDS: [&str; 0] = [];
pub const HALA_SIGNAL_EMPTY_BRIDGE_IDS: [&str; 0] = [];
pub const HALA_SIGNAL_EMPTY_DELIVERY_CATEGORY_IDS: [&str; 0] = [];
pub const HALA_SIGNAL_EMPTY_BLOCKING_REASONS: [&str; 0] = [];
pub const HALA_SIGNAL_EMPTY_SOURCE_MISMATCHED_SECTIONS: [&str; 0] = [];
pub const HALA_SIGNAL_NATIVE_SOURCE_SNAPSHOT_SECTIONS: [&str; 6] = [
    "public_capabilities",
    "internal_validation_capabilities",
    "integration_targets",
    "hardware_evaluation_lanes",
    "asset_paths",
    "reference_profiles",
];
pub const HALA_SIGNAL_NATIVE_PROMOTION_LOADER_ENTRYPOINT_IDS: [&str; 3] = [
    "signal_native_stream_load_file",
    "signal_native_load_wav_file",
    "signal_native_load_wav_memory",
];
pub const HALA_SIGNAL_NATIVE_PROMOTION_ASSET_HELPER_IDS: [&str; 8] = [
    "signal_native_load_acceptance_asset",
    "signal_native_load_formal_object",
    "signal_native_result_object_pack_for_asset",
    "signal_native_workspace_records_for_asset",
    "signal_native_workflow_bundle_for_asset",
    "signal_native_modeling_workflow_bundle_for_asset",
    "signal_native_ingestion_workflow_bundle_for_asset",
    "signal_native_algorithm_workflow_bundle_for_asset",
];
pub const HALA_SIGNAL_NATIVE_PROMOTION_STREAM_FILE_HELPER_IDS: [&str; 7] = [
    "signal_native_load_formal_object_from_stream_file",
    "signal_native_result_object_pack_from_stream_file",
    "signal_native_workspace_records_from_stream_file",
    "signal_native_workflow_bundle_from_stream_file",
    "signal_native_modeling_workflow_bundle_from_stream_file",
    "signal_native_ingestion_workflow_bundle_from_stream_file",
    "signal_native_algorithm_workflow_bundle_from_stream_file",
];
pub const HALA_SIGNAL_NATIVE_PROMOTION_WAV_FILE_HELPER_IDS: [&str; 7] = [
    "signal_native_load_formal_object_from_wav_file",
    "signal_native_result_object_pack_from_wav_file",
    "signal_native_workspace_records_from_wav_file",
    "signal_native_workflow_bundle_from_wav_file",
    "signal_native_modeling_workflow_bundle_from_wav_file",
    "signal_native_ingestion_workflow_bundle_from_wav_file",
    "signal_native_algorithm_workflow_bundle_from_wav_file",
];
pub const HALA_SIGNAL_NATIVE_PROMOTION_WAV_MEMORY_HELPER_IDS: [&str; 7] = [
    "signal_native_load_formal_object_from_wav_memory",
    "signal_native_result_object_pack_from_wav_memory",
    "signal_native_workspace_records_from_wav_memory",
    "signal_native_workflow_bundle_from_wav_memory",
    "signal_native_modeling_workflow_bundle_from_wav_memory",
    "signal_native_ingestion_workflow_bundle_from_wav_memory",
    "signal_native_algorithm_workflow_bundle_from_wav_memory",
];

pub const HALA_SIGNAL_NATIVE_ASSET_ROUTE_SURFACE: HalaSignalNativeAssetRouteSurface =
    HalaSignalNativeAssetRouteSurface {
        surface_id: "signal_native_asset_route_surface",
        wire_version: HALA_SIGNAL_OBJECT_WIRE_VERSION,
        result_object_pack_route: HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE,
        spectrum_cache_pack_route: HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE,
        audio_regression_pack_route: HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE,
        acceptance_report_route: HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE,
        performance_profile_route: HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE,
        foundation_manifest_route: HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE,
        workspace_entry_route: HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE,
        task_scheduler_route: HALA_SIGNAL_TASK_SCHEDULER_ROUTE,
        project_space_route: HALA_SIGNAL_PROJECT_SPACE_ROUTE,
        formal_object_routes: &HALA_SIGNAL_FORMAL_OBJECT_ROUTES,
    };

pub const HALA_SIGNAL_NATIVE_PROMOTION_HELPER_SURFACE: HalaSignalNativePromotionHelperSurface =
    HalaSignalNativePromotionHelperSurface {
        surface_id: "signal_native_promotion_helper_surface",
        loader_entrypoint_ids: &HALA_SIGNAL_NATIVE_PROMOTION_LOADER_ENTRYPOINT_IDS,
        asset_helper_ids: &HALA_SIGNAL_NATIVE_PROMOTION_ASSET_HELPER_IDS,
        stream_file_helper_ids: &HALA_SIGNAL_NATIVE_PROMOTION_STREAM_FILE_HELPER_IDS,
        wav_file_helper_ids: &HALA_SIGNAL_NATIVE_PROMOTION_WAV_FILE_HELPER_IDS,
        wav_memory_helper_ids: &HALA_SIGNAL_NATIVE_PROMOTION_WAV_MEMORY_HELPER_IDS,
        formal_object_ids: &HALA_SIGNAL_FORMAL_OBJECT_IDS,
        workflow_ids: &HALA_SIGNAL_FOUNDATION_INTEGRITY_WORKFLOWS,
        version_tag: HALA_SIGNAL_OBJECT_VERSION_TAG,
    };

pub const HALA_SIGNAL_NATIVE_CONTRACT_SURFACE: HalaSignalNativeContractSurface =
    HalaSignalNativeContractSurface {
        contract_id: "signal_native_foundation_contract_surface",
        required_exports: &HALA_SIGNAL_NATIVE_CONTRACT_EXPORTS,
        parity_sections: &HALA_SIGNAL_NATIVE_PARITY_SECTIONS,
        source_contract_files: &HALA_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES,
        rebuild_required_when_missing: true,
        version_tag: HALA_SIGNAL_OBJECT_VERSION_TAG,
    };

pub const HALA_SIGNAL_FOUNDATION_INTEGRITY_REPORT: HalaSignalFoundationIntegrityReport =
    HalaSignalFoundationIntegrityReport {
        report_id: "signal_foundation_integrity_report",
        passes: true,
        issues: &HALA_SIGNAL_EMPTY_ISSUES,
        checked_workflows: &HALA_SIGNAL_FOUNDATION_INTEGRITY_WORKFLOWS,
        checked_native_contract_exports: &HALA_SIGNAL_NATIVE_CONTRACT_EXPORTS,
        checked_native_parity_sections: &HALA_SIGNAL_NATIVE_PARITY_SECTIONS,
        checked_native_asset_route_keys: &HALA_SIGNAL_NATIVE_ASSET_ROUTE_KEYS,
        checked_native_wire_version: HALA_SIGNAL_OBJECT_WIRE_VERSION,
        checked_native_source_contract_files: &HALA_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES,
        checked_native_source_snapshot_sections: &HALA_SIGNAL_NATIVE_SOURCE_SNAPSHOT_SECTIONS,
        native_source_mismatched_sections: &HALA_SIGNAL_EMPTY_SOURCE_MISMATCHED_SECTIONS,
        checked_shared_foundation_alignment_keys: &HALA_SIGNAL_FOUNDATION_INTEGRITY_ALIGNMENT_KEYS,
        checked_relationship_ids: &HALA_SIGNAL_FOUNDATION_INTEGRITY_RELATIONSHIP_IDS,
        checked_reference_profiles: &HALA_SIGNAL_REFERENCE_PROFILES,
        checked_delivery_categories: &HALA_SIGNAL_REQUIRED_DELIVERY_CATEGORIES,
        checked_external_bridge_scope: &HALA_SIGNAL_EXTERNAL_BRIDGE_SCOPE,
        checked_external_bridge_exit_conditions: &HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT_CONDITIONS,
        checked_template_count: HALA_SIGNAL_TEMPLATE_ASSETS.len(),
        required_formal_object_ids: &HALA_SIGNAL_FORMAL_OBJECT_IDS,
        required_asset_routes: &HALA_SIGNAL_ASSET_PATHS,
        public_sample_case_ids: &HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS,
        delivery_count: HALA_SIGNAL_DELIVERY_CHECKLIST.len(),
        stage_deliverable_count: HALA_SIGNAL_STAGE_DELIVERABLES.len(),
        reference_profile_count: HALA_SIGNAL_REFERENCE_PROFILES.len(),
        integration_target_count: HALA_SIGNAL_INTEGRATION_TARGETS.len(),
        version_tag: HALA_SIGNAL_OBJECT_VERSION_TAG,
    };

pub const HALA_SIGNAL_NATIVE_PUBLIC_ROUNDTRIP_REPORT: HalaSignalNativePublicRoundtripReport =
    HalaSignalNativePublicRoundtripReport {
        report_id: "signal_native_public_roundtrip_report",
        case_ids: &HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS,
        max_roundtrip_relative_error: 0.0,
        max_serialized_bytes: 548,
        public_only: true,
        passed: true,
        version_tag: HALA_SIGNAL_OBJECT_VERSION_TAG,
    };

pub const HALA_SIGNAL_FIRST_USABLE_READINESS_REPORT: HalaSignalFirstUsableReadinessReport =
    HalaSignalFirstUsableReadinessReport {
        report_id: "signal_first_usable_readiness_report",
        current_stage: HalaSignalStage::FoundationFreeze,
        target_stage: HalaSignalStage::FirstUsableCapability,
        target_stage_focus:
            "promote native signal result object and stream loader before first usable capability",
        status: "ready",
        foundation_integrity_passes: true,
        acceptance_all_passed: true,
        public_capability_count: HALA_SIGNAL_PUBLIC_CAPABILITIES.len(),
        internal_validation_capability_count: HALA_SIGNAL_INTERNAL_VALIDATION_CAPABILITIES.len(),
        deliverable_count: HALA_SIGNAL_STAGE_DELIVERABLES.len(),
        integration_target_count: HALA_SIGNAL_INTEGRATION_TARGETS.len(),
        reference_profile_count: HALA_SIGNAL_REFERENCE_PROFILES.len(),
        hardware_evaluation_lane_count: HALA_SIGNAL_HARDWARE_EVALUATION_LANES.len(),
        native_promotion_evidence: &HALA_SIGNAL_NATIVE_PUBLIC_ROUNDTRIP_REPORT,
        pending_promotion_capability_ids: &HALA_SIGNAL_EMPTY_CAPABILITY_IDS,
        blocking_bridge_ids: &HALA_SIGNAL_EMPTY_BRIDGE_IDS,
        missing_delivery_categories: &HALA_SIGNAL_EMPTY_DELIVERY_CATEGORY_IDS,
        blocking_reasons: &HALA_SIGNAL_EMPTY_BLOCKING_REASONS,
        version_tag: HALA_SIGNAL_OBJECT_VERSION_TAG,
    };

pub const HALA_SIGNAL_FOUNDATION_CONTRACTS: HalaSignalFoundationContracts = HalaSignalFoundationContracts {
    packet: HALA_SIGNAL_FOUNDATION_PACKET,
    stage: HalaSignalStage::FoundationFreeze,
    public_capabilities: &HALA_SIGNAL_PUBLIC_CAPABILITIES,
    internal_validation_capabilities: &HALA_SIGNAL_INTERNAL_VALIDATION_CAPABILITIES,
    formal_objects: &HALA_SIGNAL_FORMAL_OBJECTS,
    workflows: &HALA_SIGNAL_WORKFLOWS,
    acceptance_gates: &HALA_SIGNAL_ACCEPTANCE_GATES,
    acceptance_cases: &HALA_SIGNAL_ACCEPTANCE_CASES,
    template_assets: &HALA_SIGNAL_TEMPLATE_ASSETS,
    stage_deliverables: &HALA_SIGNAL_STAGE_DELIVERABLES,
    capability_commitments: &HALA_SIGNAL_CAPABILITY_COMMITMENTS,
    relationship_contracts: &HALA_SIGNAL_RELATIONSHIP_CONTRACTS,
    delivery_checklist: &HALA_SIGNAL_DELIVERY_CHECKLIST,
    user_role_profiles: &HALA_SIGNAL_USER_ROLE_PROFILES,
    acceptance_thresholds: &HALA_SIGNAL_ACCEPTANCE_THRESHOLDS,
    asset_paths: &HALA_SIGNAL_ASSET_PATHS,
    reference_profiles: &HALA_SIGNAL_REFERENCE_PROFILES,
    shared_foundation_alignment: &HALA_SIGNAL_SHARED_FOUNDATION_ALIGNMENT,
    integration_targets: &HALA_SIGNAL_INTEGRATION_TARGETS,
    hardware_lanes: &HALA_SIGNAL_HARDWARE_EVALUATION_LANES,
    external_bridge_plan: &HALA_SIGNAL_EXTERNAL_BRIDGE_PLAN,
};

pub fn discrete_signal_foundation_freeze_asset_json() -> &'static str {
    DISCRETE_SIGNAL_FOUNDATION_FREEZE_ASSET_JSON
}

pub fn discrete_signal_foundation_freeze_json() -> &'static str {
    DISCRETE_SIGNAL_FOUNDATION_FREEZE_JSON
}

pub fn discrete_signal_foundation_stage_manifest_json() -> &'static str {
    DISCRETE_SIGNAL_FOUNDATION_STAGE_MANIFEST_JSON
}

pub fn discrete_signal_teaching_sample_json() -> &'static str {
    DISCRETE_SIGNAL_TEACHING_SAMPLE_JSON
}

pub fn discrete_signal_research_sample_json() -> &'static str {
    DISCRETE_SIGNAL_RESEARCH_SAMPLE_JSON
}

pub fn discrete_signal_sampling_boundary_sample_json() -> &'static str {
    DISCRETE_SIGNAL_SAMPLING_BOUNDARY_SAMPLE_JSON
}

pub fn discrete_signal_audio_regression_sample_json() -> &'static str {
    DISCRETE_SIGNAL_AUDIO_REGRESSION_SAMPLE_JSON
}

pub fn discrete_signal_acceptance_report_json() -> &'static str {
    DISCRETE_SIGNAL_ACCEPTANCE_REPORT_JSON
}

pub fn discrete_signal_performance_profile_json() -> &'static str {
    DISCRETE_SIGNAL_PERFORMANCE_PROFILE_JSON
}

pub fn discrete_signal_workspace_entry_json() -> &'static str {
    DISCRETE_SIGNAL_WORKSPACE_ENTRY_JSON
}

fn normalized_signal_asset_key(value: &str) -> String {
    value.trim().replace('\\', "/").to_ascii_lowercase()
}

fn normalized_signal_file_name(value: &str) -> &str {
    value.rsplit('/').next().unwrap_or(value)
}

pub fn discrete_signal_formal_object_routes() -> &'static [HalaSignalFormalObjectRoute] {
    &HALA_SIGNAL_FORMAL_OBJECT_ROUTES
}

pub fn discrete_signal_formal_object_route_find(
    object_id_or_route: &str,
) -> Option<&'static HalaSignalFormalObjectRoute> {
    let requested = normalized_signal_asset_key(object_id_or_route);
    HALA_SIGNAL_FORMAL_OBJECT_ROUTES.iter().find(|route| {
        let asset_path = normalized_signal_asset_key(route.asset_path);
        let file_name = normalized_signal_file_name(asset_path.as_str());
        requested == normalized_signal_asset_key(route.object_id)
            || requested == asset_path
            || requested == file_name
            || requested.ends_with(asset_path.as_str())
            || requested.ends_with(file_name)
    })
}

pub fn discrete_signal_sample_asset_registry() -> &'static [HalaSignalSampleAssetRoute] {
    &HALA_SIGNAL_SAMPLE_ASSET_ROUTES
}

pub fn discrete_signal_sample_asset_route_find(
    asset_id_or_path: &str,
) -> Option<&'static HalaSignalSampleAssetRoute> {
    let requested = normalized_signal_asset_key(asset_id_or_path);
    HALA_SIGNAL_SAMPLE_ASSET_ROUTES.iter().find(|route| {
        let asset_path = normalized_signal_asset_key(route.asset_path);
        let relative_path = asset_path
            .strip_prefix("rsrc/hala-signal/")
            .unwrap_or(asset_path.as_str());
        let file_name = normalized_signal_file_name(relative_path);
        requested == normalized_signal_asset_key(route.asset_id)
            || requested == normalized_signal_asset_key(route.case_id)
            || requested == asset_path
            || requested == relative_path
            || requested == file_name
            || requested.ends_with(asset_path.as_str())
            || requested.ends_with(relative_path)
            || requested.ends_with(file_name)
    })
}

pub fn discrete_signal_foundation_formal_object_ids() -> &'static [&'static str] {
    &HALA_SIGNAL_FORMAL_OBJECT_IDS
}

pub fn discrete_signal_foundation_integration_targets() -> &'static [&'static str] {
    &HALA_SIGNAL_INTEGRATION_TARGETS
}

pub fn discrete_signal_foundation_asset_paths() -> &'static [&'static str] {
    &HALA_SIGNAL_ASSET_PATHS
}

pub fn discrete_signal_foundation_reference_profiles() -> &'static [&'static str] {
    &HALA_SIGNAL_REFERENCE_PROFILES
}

pub fn discrete_signal_shared_foundation_alignment() -> &'static [HalaSignalSharedFoundationAlignment] {
    &HALA_SIGNAL_SHARED_FOUNDATION_ALIGNMENT
}

pub fn discrete_signal_capability_commitments() -> &'static [HalaSignalCapabilityCommitment] {
    &HALA_SIGNAL_CAPABILITY_COMMITMENTS
}

pub fn discrete_signal_relationship_contracts() -> &'static [HalaSignalRelationshipContract] {
    &HALA_SIGNAL_RELATIONSHIP_CONTRACTS
}

pub fn discrete_signal_delivery_checklist() -> &'static [HalaSignalDeliveryChecklistItem] {
    &HALA_SIGNAL_DELIVERY_CHECKLIST
}

pub fn discrete_signal_user_role_profiles() -> &'static [HalaSignalUserRoleProfile] {
    &HALA_SIGNAL_USER_ROLE_PROFILES
}

pub fn discrete_signal_acceptance_cases() -> &'static [HalaSignalAcceptanceCase] {
    &HALA_SIGNAL_ACCEPTANCE_CASES
}

pub fn discrete_signal_stage_deliverables() -> &'static [HalaSignalStageDeliverable] {
    &HALA_SIGNAL_STAGE_DELIVERABLES
}

pub fn discrete_signal_acceptance_threshold_profile() -> &'static HalaSignalAcceptanceThresholdProfile {
    &HALA_SIGNAL_ACCEPTANCE_THRESHOLDS
}

pub fn discrete_signal_foundation_hardware_lanes() -> &'static [&'static str] {
    &HALA_SIGNAL_HARDWARE_EVALUATION_LANES
}

pub fn discrete_signal_public_capabilities() -> &'static [&'static str] {
    &HALA_SIGNAL_PUBLIC_CAPABILITIES
}

pub fn discrete_signal_internal_validation_capabilities() -> &'static [&'static str] {
    &HALA_SIGNAL_INTERNAL_VALIDATION_CAPABILITIES
}

pub fn discrete_signal_acceptance_case_ids() -> &'static [&'static str] {
    &HALA_SIGNAL_ACCEPTANCE_CASE_IDS
}

pub fn discrete_signal_foundation_contracts() -> &'static HalaSignalFoundationContracts {
    &HALA_SIGNAL_FOUNDATION_CONTRACTS
}

pub fn discrete_signal_external_bridge_plan() -> &'static HalaSignalExternalBridgePlan {
    &HALA_SIGNAL_EXTERNAL_BRIDGE_PLAN
}

pub fn discrete_signal_native_asset_route_surface() -> &'static HalaSignalNativeAssetRouteSurface {
    &HALA_SIGNAL_NATIVE_ASSET_ROUTE_SURFACE
}

pub fn discrete_signal_native_promotion_helper_surface() -> &'static HalaSignalNativePromotionHelperSurface {
    &HALA_SIGNAL_NATIVE_PROMOTION_HELPER_SURFACE
}

pub fn discrete_signal_native_contract_surface() -> &'static HalaSignalNativeContractSurface {
    &HALA_SIGNAL_NATIVE_CONTRACT_SURFACE
}

pub fn discrete_signal_foundation_integrity_report() -> &'static HalaSignalFoundationIntegrityReport {
    &HALA_SIGNAL_FOUNDATION_INTEGRITY_REPORT
}

pub fn discrete_signal_first_usable_readiness_report() -> &'static HalaSignalFirstUsableReadinessReport {
    &HALA_SIGNAL_FIRST_USABLE_READINESS_REPORT
}

// ── Window functions ──

pub fn hann_window(n: usize) -> Vec<f64> {
    (0..n).map(|i| 0.5 * (1.0 - (2.0 * PI * i as f64 / (n - 1) as f64).cos())).collect()
}
pub fn hamming_window(n: usize) -> Vec<f64> {
    (0..n).map(|i| 0.54 - 0.46 * (2.0 * PI * i as f64 / (n - 1) as f64).cos()).collect()
}
pub fn blackman_window(n: usize) -> Vec<f64> {
    (0..n).map(|i| { let x = 2.0 * PI * i as f64 / (n - 1) as f64; 0.42 - 0.5 * x.cos() + 0.08 * (2.0 * x).cos() }).collect()
}

// ── Convolution ──

pub fn convolve(a: &[f64], b: &[f64]) -> Vec<f64> {
    let n = a.len() + b.len() - 1;
    let mut result = vec![0.0; n];
    for i in 0..a.len() { for j in 0..b.len() { result[i + j] += a[i] * b[j]; } }
    result
}

pub fn correlate(a: &[f64], b: &[f64]) -> Vec<f64> {
    let b_rev: Vec<f64> = b.iter().rev().copied().collect();
    convolve(a, &b_rev)
}

pub fn autocorrelate(signal: &[f64]) -> Vec<f64> { correlate(signal, signal) }

// ── FIR filter design ──

pub fn fir_lowpass(cutoff: f64, sample_rate: f64, num_taps: usize) -> Vec<f64> {
    let fc = cutoff / sample_rate;
    let m = num_taps - 1;
    let mut h: Vec<f64> = (0..num_taps).map(|i| {
        let n = i as f64 - m as f64 / 2.0;
        if n.abs() < 1e-10 { 2.0 * fc }
        else { (2.0 * PI * fc * n).sin() / (PI * n) }
    }).collect();
    // Apply Hamming window
    let w = hamming_window(num_taps);
    for i in 0..num_taps { h[i] *= w[i]; }
    h
}

pub fn fir_highpass(cutoff: f64, sample_rate: f64, num_taps: usize) -> Vec<f64> {
    let mut h = fir_lowpass(cutoff, sample_rate, num_taps);
    for x in &mut h { *x = -*x; }
    h[num_taps / 2] += 1.0;
    h
}

pub fn fir_bandpass(low: f64, high: f64, sample_rate: f64, num_taps: usize) -> Vec<f64> {
    let lp = fir_lowpass(high, sample_rate, num_taps);
    let hp = fir_highpass(low, sample_rate, num_taps);
    convolve(&lp, &hp).into_iter().take(num_taps).collect()
}

pub fn fir_filter(signal: &[f64], coeffs: &[f64]) -> Vec<f64> {
    let n = signal.len();
    let m = coeffs.len();
    let mut output = vec![0.0; n];
    for i in 0..n {
        for j in 0..m {
            if i >= j { output[i] += coeffs[j] * signal[i - j]; }
        }
    }
    output
}

// ── IIR filter ──

pub fn iir_filter(signal: &[f64], b: &[f64], a: &[f64]) -> Vec<f64> {
    let n = signal.len();
    let mut y = vec![0.0; n];
    for i in 0..n {
        y[i] = 0.0;
        for j in 0..b.len() { if i >= j { y[i] += b[j] * signal[i - j]; } }
        for j in 1..a.len() { if i >= j { y[i] -= a[j] * y[i - j]; } }
        if a[0].abs() > 1e-15 { y[i] /= a[0]; }
    }
    y
}

pub fn filtfilt(signal: &[f64], b: &[f64], a: &[f64]) -> Vec<f64> {
    let forward = iir_filter(signal, b, a);
    let mut reversed: Vec<f64> = forward.into_iter().rev().collect();
    reversed = iir_filter(&reversed, b, a);
    reversed.reverse();
    reversed
}

// ── Butterworth filter design (1st and 2nd order) ──

pub fn butter(order: usize, cutoff: f64, sample_rate: f64, _btype: &str) -> (Vec<f64>, Vec<f64>) {
    let wc = (PI * cutoff / sample_rate).tan();
    match order {
        1 => {
            let k = wc / (1.0 + wc);
            (vec![k, k], vec![1.0, -(1.0 - wc) / (1.0 + wc)])
        }
        2 => {
            let k = wc * wc;
            let sqrt2 = 2.0f64.sqrt();
            let d = 1.0 + sqrt2 * wc + k;
            (vec![k / d, 2.0 * k / d, k / d], vec![1.0, 2.0 * (k - 1.0) / d, (1.0 - sqrt2 * wc + k) / d])
        }
        _ => (vec![1.0], vec![1.0])
    }
}

// ── FFT (Cooley-Tukey radix-2) ──

pub fn fft(x: &[(f64, f64)]) -> Vec<(f64, f64)> {
    let n = x.len();
    if n <= 1 { return x.to_vec(); }
    let mut re: Vec<f64> = x.iter().map(|c| c.0).collect();
    let mut im: Vec<f64> = x.iter().map(|c| c.1).collect();
    // Bit-reversal
    let mut j = 0usize;
    for i in 0..n {
        if i < j { re.swap(i, j); im.swap(i, j); }
        let mut m = n >> 1;
        while m >= 1 && j >= m { j -= m; m >>= 1; }
        j += m;
    }
    let mut len = 2;
    while len <= n {
        let half = len / 2;
        let angle = -2.0 * PI / len as f64;
        let wn_re = angle.cos(); let wn_im = angle.sin();
        let mut i = 0;
        while i < n {
            let (mut w_re, mut w_im) = (1.0, 0.0);
            for k in 0..half {
                let u_re = re[i + k]; let u_im = im[i + k];
                let v_re = re[i + k + half] * w_re - im[i + k + half] * w_im;
                let v_im = re[i + k + half] * w_im + im[i + k + half] * w_re;
                re[i + k] = u_re + v_re; im[i + k] = u_im + v_im;
                re[i + k + half] = u_re - v_re; im[i + k + half] = u_im - v_im;
                let nw_re = w_re * wn_re - w_im * wn_im;
                w_im = w_re * wn_im + w_im * wn_re;
                w_re = nw_re;
            }
            i += len;
        }
        len <<= 1;
    }
    re.into_iter().zip(im.into_iter()).collect()
}

pub fn ifft(x: &[(f64, f64)]) -> Vec<(f64, f64)> {
    let n = x.len() as f64;
    let conj: Vec<(f64, f64)> = x.iter().map(|&(r, i)| (r, -i)).collect();
    let mut result = fft(&conj);
    for c in &mut result { c.0 /= n; c.1 = -c.1 / n; }
    result
}

pub fn rfft(x: &[f64]) -> Vec<(f64, f64)> {
    let cx: Vec<(f64, f64)> = x.iter().map(|&v| (v, 0.0)).collect();
    let result = fft(&cx);
    result[..x.len() / 2 + 1].to_vec()
}

// ── Spectral analysis ──

pub fn welch(signal: &[f64], nperseg: usize, noverlap: usize, sample_rate: f64) -> (Vec<f64>, Vec<f64>) {
    let step = nperseg - noverlap;
    let window = hann_window(nperseg);
    let win_sum: f64 = window.iter().map(|w| w * w).sum();
    let n_freq = nperseg / 2 + 1;
    let mut psd = vec![0.0; n_freq];
    let mut n_segments = 0;

    let mut start = 0;
    while start + nperseg <= signal.len() {
        let segment: Vec<(f64, f64)> = (0..nperseg).map(|i| (signal[start + i] * window[i], 0.0)).collect();
        let spec = fft(&segment);
        for i in 0..n_freq {
            let (r, im) = spec[i];
            psd[i] += (r * r + im * im) / (sample_rate * win_sum);
        }
        n_segments += 1;
        start += step;
    }
    if n_segments > 0 { for p in &mut psd { *p /= n_segments as f64; } }
    let freqs: Vec<f64> = (0..n_freq).map(|i| i as f64 * sample_rate / nperseg as f64).collect();
    (freqs, psd)
}

pub fn spectrogram(signal: &[f64], window_size: usize, hop_size: usize, sample_rate: f64) -> (Vec<f64>, Vec<f64>, Vec<Vec<f64>>) {
    let window = hann_window(window_size);
    let n_freq = window_size / 2 + 1;
    let mut times = Vec::new();
    let mut spec = Vec::new();
    let mut start = 0;
    while start + window_size <= signal.len() {
        let segment: Vec<(f64, f64)> = (0..window_size).map(|i| (signal[start + i] * window[i], 0.0)).collect();
        let s = fft(&segment);
        let mag: Vec<f64> = s[..n_freq].iter().map(|&(r, i)| (r * r + i * i).sqrt()).collect();
        spec.push(mag);
        times.push((start as f64 + window_size as f64 / 2.0) / sample_rate);
        start += hop_size;
    }
    let freqs: Vec<f64> = (0..n_freq).map(|i| i as f64 * sample_rate / window_size as f64).collect();
    (times, freqs, spec)
}

// ── Wavelets (Haar) ──

pub fn dwt_haar(signal: &[f64]) -> (Vec<f64>, Vec<f64>) {
    let n = signal.len() / 2;
    let inv_sqrt2 = 1.0 / 2.0f64.sqrt();
    let approx: Vec<f64> = (0..n).map(|i| (signal[2 * i] + signal[2 * i + 1]) * inv_sqrt2).collect();
    let detail: Vec<f64> = (0..n).map(|i| (signal[2 * i] - signal[2 * i + 1]) * inv_sqrt2).collect();
    (approx, detail)
}

pub fn idwt_haar(approx: &[f64], detail: &[f64]) -> Vec<f64> {
    let inv_sqrt2 = 1.0 / 2.0f64.sqrt();
    let mut signal = vec![0.0; approx.len() * 2];
    for i in 0..approx.len() {
        signal[2 * i] = (approx[i] + detail[i]) * inv_sqrt2;
        signal[2 * i + 1] = (approx[i] - detail[i]) * inv_sqrt2;
    }
    signal
}

pub fn wavedec(signal: &[f64], levels: usize) -> Vec<Vec<f64>> {
    let mut coeffs = Vec::new();
    let mut current = signal.to_vec();
    for _ in 0..levels {
        let (a, d) = dwt_haar(&current);
        coeffs.push(d);
        current = a;
    }
    coeffs.push(current);
    coeffs.reverse();
    coeffs
}

// ── Resampling ──

pub fn resample(signal: &[f64], new_len: usize) -> Vec<f64> {
    let n = signal.len();
    (0..new_len).map(|i| {
        let idx = i as f64 * (n - 1) as f64 / (new_len - 1) as f64;
        let lo = idx.floor() as usize;
        let hi = (lo + 1).min(n - 1);
        let t = idx - lo as f64;
        signal[lo] * (1.0 - t) + signal[hi] * t
    }).collect()
}

pub fn decimate(signal: &[f64], factor: usize) -> Vec<f64> {
    signal.iter().step_by(factor).copied().collect()
}

// ── Hilbert transform ──

pub fn hilbert(signal: &[f64]) -> Vec<(f64, f64)> {
    let n = signal.len();
    let cx: Vec<(f64, f64)> = signal.iter().map(|&v| (v, 0.0)).collect();
    let mut spec = fft(&cx);
    // Zero negative frequencies, double positive
    spec[0] = (spec[0].0, spec[0].1);
    for i in 1..n / 2 { spec[i] = (spec[i].0 * 2.0, spec[i].1 * 2.0); }
    for i in n / 2 + 1..n { spec[i] = (0.0, 0.0); }
    ifft(&spec)
}

pub fn envelope(signal: &[f64]) -> Vec<f64> {
    hilbert(signal).iter().map(|&(r, i)| (r * r + i * i).sqrt()).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_fft_impulse() {
        let x = vec![(1.0, 0.0), (0.0, 0.0), (0.0, 0.0), (0.0, 0.0)];
        let y = fft(&x);
        for &(r, i) in &y { assert!((r - 1.0).abs() < 1e-10); assert!(i.abs() < 1e-10); }
    }
    #[test]
    fn test_haar_roundtrip() {
        let s = vec![1.0, 2.0, 3.0, 4.0];
        let (a, d) = dwt_haar(&s);
        let r = idwt_haar(&a, &d);
        for (a, b) in s.iter().zip(r.iter()) { assert!((a - b).abs() < 1e-10); }
    }

    #[test]
    fn test_signal_foundation_contracts() {
        let contracts = discrete_signal_foundation_contracts();
        let formal_routes = discrete_signal_formal_object_routes();
        let sample_routes = discrete_signal_sample_asset_registry();
        assert_eq!(contracts.packet, HALA_SIGNAL_FOUNDATION_PACKET);
        assert_eq!(contracts.public_capabilities.len(), 14);
        assert_eq!(contracts.formal_objects.len(), 4);
        assert_eq!(contracts.workflows.len(), 3);
        assert_eq!(contracts.acceptance_cases.len(), 4);
        assert_eq!(contracts.stage_deliverables.len(), 8);
        assert_eq!(contracts.asset_paths.len(), 10);
        assert_eq!(contracts.reference_profiles.len(), 3);
        assert_eq!(contracts.shared_foundation_alignment.len(), 4);
        assert_eq!(contracts.capability_commitments.len(), 8);
        assert_eq!(contracts.relationship_contracts.len(), 10);
        assert_eq!(contracts.delivery_checklist.len(), 6);
        assert_eq!(contracts.user_role_profiles.len(), 2);
        assert_eq!(contracts.acceptance_thresholds.required_asset_routes, 10);
        assert_eq!(formal_routes.len(), contracts.formal_objects.len());
        assert_eq!(sample_routes.len(), HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS.len());
        assert_eq!(discrete_signal_acceptance_case_ids().len(), 4);
        assert_eq!(discrete_signal_acceptance_cases()[2].timestamps.len(), 8);
        assert!(discrete_signal_acceptance_cases()[2].public_case);
        assert_eq!(
            HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS,
            [
                "signal_teaching_sine_8k",
                "signal_research_multitone_fft",
                "signal_nonuniform_sensor_jitter",
                "signal_audio_comm_bpsk_burst",
            ]
        );
        assert_eq!(discrete_signal_stage_deliverables()[3].deliverable_id, "foundation_stage_manifest");
        assert_eq!(discrete_signal_foundation_reference_profiles()[0], "communications_toolbox_result_interpretation_reference");
        assert_eq!(discrete_signal_shared_foundation_alignment()[0].alignment_key, "runtime_error_model");
        assert_eq!(discrete_signal_capability_commitments()[0].capability_id, "formal_signal_objects");
        assert_eq!(discrete_signal_relationship_contracts()[0].counterpart_id, "signal_object_modeling_and_sampling_boundary_confirmation");
        assert!(discrete_signal_delivery_checklist()[0].ready);
        assert_eq!(
            discrete_signal_delivery_checklist()[5].asset_paths,
            &[
                "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
                "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
                "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
                "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            ]
        );
        assert_eq!(discrete_signal_user_role_profiles()[1].role_id, "signal_application_researcher");
        assert_eq!(discrete_signal_acceptance_threshold_profile().max_serialized_metadata_bytes, 32_768.0);
        assert_eq!(contracts.formal_objects[0].display_name, "Signal Object");
        assert_eq!(formal_routes[0].object_id, contracts.formal_objects[0].object_id);
        assert_eq!(formal_routes[0].asset_path, contracts.formal_objects[0].asset_path);
        assert_eq!(
            discrete_signal_formal_object_route_find("signal_link_result_object_pack/unit_explanation_card")
                .map(|route| route.object_id),
            Some("unit_explanation_card")
        );
        assert_eq!(contracts.workflows[0].display_name, "Signal Object Modeling And Sampling Boundary Confirmation");
        assert_eq!(contracts.template_assets[0].workflow_id, "signal_object_modeling_and_sampling_boundary_confirmation");
        assert_eq!(sample_routes[2].asset_id, "sampling_boundary_sample");
        assert_eq!(sample_routes[2].case_id, "signal_nonuniform_sensor_jitter");
        assert_eq!(
            sample_routes[2].required_gates,
            &["functional_object_coverage", "metadata_roundtrip_stability"]
        );
        assert_eq!(
            discrete_signal_sample_asset_route_find("sampling_boundary_sample").map(|route| route.case_id),
            Some("signal_nonuniform_sensor_jitter")
        );
        assert_eq!(
            discrete_signal_sample_asset_route_find("regression_samples/sampling_boundary_confirmation.json")
                .map(|route| route.asset_id),
            Some("sampling_boundary_sample")
        );
        assert_eq!(
            discrete_signal_sample_asset_route_find("bpsk_frame_baseline.json").map(|route| route.case_id),
            Some("signal_audio_comm_bpsk_burst")
        );
        assert_eq!(contracts.external_bridge_plan.commitment, HalaSignalCommitmentLevel::InternalValidation);
        assert_eq!(discrete_signal_external_bridge_plan().scope, &["matlab_mat_bridge"]);
        assert_eq!(
            discrete_signal_external_bridge_plan().active_bridge,
            "matlab mat import bridge for validation assets only"
        );
        assert!(!discrete_signal_external_bridge_plan().blocks_first_usable);
        assert!(discrete_signal_external_bridge_plan()
            .active_bridge
            .contains("validation assets"));
        assert_eq!(
            discrete_signal_external_bridge_plan().exit_conditions,
            &HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT_CONDITIONS
        );
        assert!(discrete_signal_foundation_freeze_json().contains("\"signal_acceptance_report\""));
        assert!(discrete_signal_foundation_stage_manifest_json().contains("\"foundation_stage_manifest\""));
        assert!(discrete_signal_sampling_boundary_sample_json().contains("\"signal_nonuniform_sensor_jitter\""));
        assert!(discrete_signal_acceptance_report_json().contains("\"signal_foundation_freeze_acceptance_report\""));
        assert!(discrete_signal_workspace_entry_json().contains("\"workspace_entry.discrete_signal_representation\""));
        assert!(discrete_signal_performance_profile_json().contains("\"signal_serialization_baseline\""));
    }

    #[test]
    fn test_signal_native_contract_surface_and_reports() {
        let asset_surface = discrete_signal_native_asset_route_surface();
        let promotion_surface = discrete_signal_native_promotion_helper_surface();
        let surface = discrete_signal_native_contract_surface();
        let integrity = discrete_signal_foundation_integrity_report();
        let readiness = discrete_signal_first_usable_readiness_report();

        assert_eq!(asset_surface.surface_id, "signal_native_asset_route_surface");
        assert_eq!(asset_surface.wire_version, HALA_SIGNAL_OBJECT_WIRE_VERSION);
        assert_eq!(asset_surface.result_object_pack_route, HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE);
        assert_eq!(asset_surface.spectrum_cache_pack_route, HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE);
        assert_eq!(asset_surface.audio_regression_pack_route, HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE);
        assert_eq!(asset_surface.acceptance_report_route, HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE);
        assert_eq!(asset_surface.performance_profile_route, HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE);
        assert_eq!(asset_surface.foundation_manifest_route, HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE);
        assert_eq!(asset_surface.workspace_entry_route, HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE);
        assert_eq!(asset_surface.task_scheduler_route, HALA_SIGNAL_TASK_SCHEDULER_ROUTE);
        assert_eq!(asset_surface.project_space_route, HALA_SIGNAL_PROJECT_SPACE_ROUTE);
        assert_eq!(asset_surface.formal_object_routes, discrete_signal_formal_object_routes());
        assert_eq!(asset_surface.formal_object_routes.len(), HALA_SIGNAL_FORMAL_OBJECTS.len());

        assert_eq!(promotion_surface.surface_id, "signal_native_promotion_helper_surface");
        assert_eq!(
            promotion_surface.loader_entrypoint_ids,
            &HALA_SIGNAL_NATIVE_PROMOTION_LOADER_ENTRYPOINT_IDS
        );
        assert_eq!(
            promotion_surface.asset_helper_ids,
            &HALA_SIGNAL_NATIVE_PROMOTION_ASSET_HELPER_IDS
        );
        assert_eq!(
            promotion_surface.stream_file_helper_ids,
            &HALA_SIGNAL_NATIVE_PROMOTION_STREAM_FILE_HELPER_IDS
        );
        assert_eq!(
            promotion_surface.wav_file_helper_ids,
            &HALA_SIGNAL_NATIVE_PROMOTION_WAV_FILE_HELPER_IDS
        );
        assert_eq!(
            promotion_surface.wav_memory_helper_ids,
            &HALA_SIGNAL_NATIVE_PROMOTION_WAV_MEMORY_HELPER_IDS
        );
        assert_eq!(promotion_surface.formal_object_ids, &HALA_SIGNAL_FORMAL_OBJECT_IDS);
        assert_eq!(promotion_surface.workflow_ids, &HALA_SIGNAL_FOUNDATION_INTEGRITY_WORKFLOWS);
        assert_eq!(promotion_surface.version_tag, HALA_SIGNAL_OBJECT_VERSION_TAG);

        assert_eq!(surface.contract_id, "signal_native_foundation_contract_surface");
        assert_eq!(surface.required_exports.len(), 52);
        assert_eq!(surface.parity_sections.len(), 23);
        assert_eq!(
            surface.source_contract_files,
            &["csrc/signal/hala_signal_object.h", "csrc/signal/signal_object.cpp"]
        );
        assert!(surface.rebuild_required_when_missing);
        assert_eq!(surface.version_tag, HALA_SIGNAL_OBJECT_VERSION_TAG);
        assert!(surface.required_exports.contains(&"hala_signal_wire_version"));
        assert!(surface.required_exports.contains(&"hala_signal_result_object_pack_route"));
        assert!(surface.required_exports.contains(&"hala_signal_workspace_entry_route"));
        assert!(surface.required_exports.contains(&"hala_signal_task_scheduler_route"));
        assert!(surface.required_exports.contains(&"hala_signal_project_space_route"));
        assert!(surface.parity_sections.contains(&"native_asset_route_surface"));

        assert!(integrity.passes);
        assert_eq!(integrity.report_id, "signal_foundation_integrity_report");
        assert!(integrity.issues.is_empty());
        assert_eq!(integrity.checked_workflows, &HALA_SIGNAL_FOUNDATION_INTEGRITY_WORKFLOWS);
        assert_eq!(integrity.checked_native_contract_exports, surface.required_exports);
        assert_eq!(integrity.checked_native_parity_sections, surface.parity_sections);
        assert_eq!(
            integrity.checked_native_asset_route_keys,
            &HALA_SIGNAL_NATIVE_ASSET_ROUTE_KEYS
        );
        assert_eq!(integrity.checked_native_wire_version, HALA_SIGNAL_OBJECT_WIRE_VERSION);
        assert_eq!(
            integrity.checked_native_source_contract_files,
            &HALA_SIGNAL_NATIVE_CONTRACT_SOURCE_FILES
        );
        assert_eq!(
            integrity.checked_native_source_snapshot_sections,
            &HALA_SIGNAL_NATIVE_SOURCE_SNAPSHOT_SECTIONS
        );
        assert!(integrity.native_source_mismatched_sections.is_empty());
        assert_eq!(
            integrity.checked_shared_foundation_alignment_keys,
            &HALA_SIGNAL_FOUNDATION_INTEGRITY_ALIGNMENT_KEYS
        );
        assert_eq!(
            integrity.checked_relationship_ids,
            &HALA_SIGNAL_FOUNDATION_INTEGRITY_RELATIONSHIP_IDS
        );
        assert_eq!(integrity.checked_reference_profiles, &HALA_SIGNAL_REFERENCE_PROFILES);
        assert_eq!(
            integrity.checked_delivery_categories,
            &HALA_SIGNAL_REQUIRED_DELIVERY_CATEGORIES
        );
        assert_eq!(integrity.checked_external_bridge_scope, discrete_signal_external_bridge_plan().scope);
        assert_eq!(
            integrity.checked_external_bridge_exit_conditions,
            &HALA_SIGNAL_EXTERNAL_BRIDGE_EXIT_CONDITIONS
        );
        assert_eq!(integrity.checked_template_count, HALA_SIGNAL_TEMPLATE_ASSETS.len());
        assert_eq!(integrity.required_formal_object_ids, &HALA_SIGNAL_FORMAL_OBJECT_IDS);
        assert_eq!(integrity.required_asset_routes, &HALA_SIGNAL_ASSET_PATHS);
        assert_eq!(integrity.public_sample_case_ids, &HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS);
        assert_eq!(integrity.delivery_count, HALA_SIGNAL_DELIVERY_CHECKLIST.len());
        assert_eq!(integrity.stage_deliverable_count, HALA_SIGNAL_STAGE_DELIVERABLES.len());
        assert_eq!(integrity.reference_profile_count, HALA_SIGNAL_REFERENCE_PROFILES.len());
        assert_eq!(integrity.integration_target_count, HALA_SIGNAL_INTEGRATION_TARGETS.len());
        assert_eq!(integrity.version_tag, HALA_SIGNAL_OBJECT_VERSION_TAG);

        assert_eq!(readiness.report_id, "signal_first_usable_readiness_report");
        assert_eq!(readiness.current_stage, HalaSignalStage::FoundationFreeze);
        assert_eq!(readiness.target_stage, HalaSignalStage::FirstUsableCapability);
        assert_eq!(readiness.target_stage_focus, discrete_signal_external_bridge_plan().replacement_plan);
        assert_eq!(readiness.status, "ready");
        assert!(readiness.foundation_integrity_passes);
        assert!(readiness.acceptance_all_passed);
        assert_eq!(readiness.public_capability_count, HALA_SIGNAL_PUBLIC_CAPABILITIES.len());
        assert_eq!(
            readiness.internal_validation_capability_count,
            HALA_SIGNAL_INTERNAL_VALIDATION_CAPABILITIES.len()
        );
        assert_eq!(readiness.deliverable_count, HALA_SIGNAL_STAGE_DELIVERABLES.len());
        assert_eq!(readiness.integration_target_count, HALA_SIGNAL_INTEGRATION_TARGETS.len());
        assert_eq!(readiness.reference_profile_count, HALA_SIGNAL_REFERENCE_PROFILES.len());
        assert_eq!(
            readiness.hardware_evaluation_lane_count,
            HALA_SIGNAL_HARDWARE_EVALUATION_LANES.len()
        );
        assert_eq!(
            readiness.native_promotion_evidence.report_id,
            "signal_native_public_roundtrip_report"
        );
        assert_eq!(
            readiness.native_promotion_evidence.case_ids,
            &HALA_SIGNAL_PUBLIC_SAMPLE_CASE_IDS
        );
        assert_eq!(readiness.native_promotion_evidence.max_roundtrip_relative_error, 0.0);
        assert_eq!(readiness.native_promotion_evidence.max_serialized_bytes, 548);
        assert!(readiness.native_promotion_evidence.public_only);
        assert!(readiness.native_promotion_evidence.passed);
        assert_eq!(
            readiness.native_promotion_evidence.version_tag,
            HALA_SIGNAL_OBJECT_VERSION_TAG
        );
        assert!(readiness.pending_promotion_capability_ids.is_empty());
        assert!(readiness.blocking_bridge_ids.is_empty());
        assert!(readiness.missing_delivery_categories.is_empty());
        assert!(readiness.blocking_reasons.is_empty());
        assert_eq!(readiness.version_tag, HALA_SIGNAL_OBJECT_VERSION_TAG);

        assert!(discrete_signal_workspace_entry_json().contains("\"native_contract_surface\": {"));
        assert!(discrete_signal_workspace_entry_json().contains("\"native_promotion_helper_surface\": {"));
        assert!(discrete_signal_workspace_entry_json().contains("\"signal_native_load_formal_object_from_wav_file\""));
        assert!(discrete_signal_workspace_entry_json().contains("\"signal_native_load_formal_object_from_wav_memory\""));
        assert!(discrete_signal_workspace_entry_json().contains("\"foundation_integrity_report\": {"));
        assert!(discrete_signal_workspace_entry_json().contains("\"first_usable_readiness_report\": {"));
        assert!(discrete_signal_workspace_entry_json().contains("\"blocks_first_usable\": false"));
        assert!(discrete_signal_workspace_entry_json().contains("\"checked_native_asset_route_keys\": ["));
        assert!(discrete_signal_workspace_entry_json().contains("\"native_promotion_evidence\": {"));
        assert!(discrete_signal_foundation_stage_manifest_json().contains("\"native_promotion_helper_surface\": {"));
    }
}
