//! HaLa Robotics — Kinematics, dynamics, path planning, quaternions

pub mod foundation;
pub use foundation::{
    HalaRoboticsKinematicsAcceptanceCase, HalaRoboticsKinematicsAcceptanceGate,
    HalaRoboticsKinematicsAlignmentEntry, HalaRoboticsKinematicsAssetDocument,
    HalaRoboticsKinematicsBackflowTargetEntry, HalaRoboticsKinematicsBridgeExitPlan,
    HalaRoboticsKinematicsCapabilityContract, HalaRoboticsKinematicsCommitmentLevel,
    HalaRoboticsKinematicsExternalBridge, HalaRoboticsKinematicsExternalBridgePolicy,
    HalaRoboticsKinematicsFormalAssetPack, HalaRoboticsKinematicsFormalObject,
    HalaRoboticsKinematicsFoundationContracts, HalaRoboticsKinematicsFoundationPacket,
    HalaRoboticsKinematicsFoundationReadiness, HalaRoboticsKinematicsFoundationWorkspaceEntry,
    HalaRoboticsKinematicsGateDimension, HalaRoboticsKinematicsHardwareEvaluationLaneEntry,
    HalaRoboticsKinematicsHardwarePromotionLane, HalaRoboticsKinematicsHardwarePromotionProfile,
    HalaRoboticsKinematicsIntegrationTargetEntry, HalaRoboticsKinematicsPerformanceBaseline,
    HalaRoboticsKinematicsPromotionRule, HalaRoboticsKinematicsPublicSampleContract,
    HalaRoboticsKinematicsPublicSampleInventory, HalaRoboticsKinematicsPublicSamplePackage,
    HalaRoboticsKinematicsReferenceProfileEntry, HalaRoboticsKinematicsRuntimeAlignmentEntry,
    HalaRoboticsKinematicsResultInterpretation, HalaRoboticsKinematicsSampleBundle,
    HalaRoboticsKinematicsSampleKind,
    HalaRoboticsKinematicsSharedFoundationReusePoint, HalaRoboticsKinematicsStage,
    HalaRoboticsKinematicsStageDeliverable, HalaRoboticsKinematicsStageManifest,
    HalaRoboticsKinematicsTemplateAsset, HalaRoboticsKinematicsWorkflowContract,
    HalaRoboticsKinematicsWorkspaceEntryRoute, HalaRoboticsKinematicsWorkspaceHandoff,
    HALA_ROBOTICS_KINEMATICS_ACCEPTANCE_CONDITION_METRIC_ID, HALA_ROBOTICS_KINEMATICS_ASSET_PATHS,
    HALA_ROBOTICS_KINEMATICS_BRIDGE_EXIT_JSON, HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID,
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_BACKFLOW_TARGETS, HALA_ROBOTICS_KINEMATICS_FOUNDATION_JSON,
    HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET, HALA_ROBOTICS_KINEMATICS_FROZEN_OBJECTS,
    HALA_ROBOTICS_KINEMATICS_HARDWARE_EVALUATION_LANES,
    HALA_ROBOTICS_KINEMATICS_HARDWARE_PROMOTION_JSON, HALA_ROBOTICS_KINEMATICS_INTEGRATION_TARGETS,
    HALA_ROBOTICS_KINEMATICS_INTERNAL_VALIDATION_CAPABILITIES,
    HALA_ROBOTICS_KINEMATICS_PUBLIC_CAPABILITIES, HALA_ROBOTICS_KINEMATICS_REFERENCE_PROFILES,
    HALA_ROBOTICS_KINEMATICS_RUNTIME_ALIGNMENT, HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JSON,
    HALA_ROBOTICS_KINEMATICS_SAMPLE_SENSOR_JSON, HALA_ROBOTICS_KINEMATICS_SAMPLE_TEACHING_JSON,
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_DYNAMICS_REPLAY_JSON,
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_PLANNING_JSON, HALA_ROBOTICS_KINEMATICS_TEMPLATE_SENSOR_JSON,
    HALA_ROBOTICS_KINEMATICS_TEMPLATE_TEACHING_JSON, HALA_ROBOTICS_KINEMATICS_VERSION_TAG,
    HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID, HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_JSON,
};

use std::collections::BTreeMap;
pub fn hala_robotics_kinematics_foundation_json() -> &'static str {
    foundation::hala_robotics_kinematics_foundation_json()
}

pub fn hala_robotics_kinematics_workspace_entry_json() -> &'static str {
    foundation::hala_robotics_kinematics_workspace_entry_json()
}

pub fn hala_robotics_kinematics_foundation_contracts(
) -> &'static HalaRoboticsKinematicsFoundationContracts {
    foundation::hala_robotics_kinematics_foundation_contracts()
}

pub fn hala_robotics_kinematics_foundation_packet(
) -> &'static HalaRoboticsKinematicsFoundationPacket {
    foundation::hala_robotics_kinematics_foundation_packet()
}

pub fn hala_robotics_kinematics_foundation_readiness() -> HalaRoboticsKinematicsFoundationReadiness
{
    foundation::hala_robotics_kinematics_foundation_readiness()
}

pub fn hala_robotics_kinematics_workspace_entry() -> HalaRoboticsKinematicsFoundationWorkspaceEntry
{
    foundation::hala_robotics_kinematics_workspace_entry()
}

pub fn hala_robotics_kinematics_stage_manifest() -> HalaRoboticsKinematicsStageManifest {
    foundation::hala_robotics_kinematics_stage_manifest()
}

pub fn hala_robotics_kinematics_assets() -> BTreeMap<&'static str, &'static str> {
    foundation::hala_robotics_kinematics_assets()
}

pub fn hala_robotics_kinematics_frozen_object_ids() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_frozen_object_ids()
}

pub fn hala_robotics_kinematics_public_capability_ids() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_public_capability_ids()
}

pub fn hala_robotics_kinematics_internal_validation_capability_ids() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_internal_validation_capability_ids()
}

pub fn hala_robotics_kinematics_runtime_alignment() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_runtime_alignment()
}

pub fn hala_robotics_kinematics_runtime_alignment_count() -> usize {
    foundation::hala_robotics_kinematics_runtime_alignment_count()
}

pub fn hala_robotics_kinematics_runtime_alignment_at(index: usize) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_runtime_alignment_at(index)
}

pub fn hala_robotics_kinematics_runtime_alignment_find(value: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_runtime_alignment_find(value)
}

pub fn hala_robotics_kinematics_runtime_alignment_entries(
) -> &'static [HalaRoboticsKinematicsRuntimeAlignmentEntry] {
    foundation::hala_robotics_kinematics_runtime_alignment_entries()
}

pub fn hala_robotics_kinematics_integration_targets() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_integration_targets()
}

pub fn hala_robotics_kinematics_integration_target_count() -> usize {
    foundation::hala_robotics_kinematics_integration_target_count()
}

pub fn hala_robotics_kinematics_integration_target_at(index: usize) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_integration_target_at(index)
}

pub fn hala_robotics_kinematics_integration_target(target: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_integration_target(target)
}

pub fn hala_robotics_kinematics_integration_target_find(target: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_integration_target_find(target)
}

pub fn hala_robotics_kinematics_integration_target_entries(
) -> &'static [HalaRoboticsKinematicsIntegrationTargetEntry] {
    foundation::hala_robotics_kinematics_integration_target_entries()
}

pub fn hala_robotics_kinematics_reference_profiles() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_reference_profiles()
}

pub fn hala_robotics_kinematics_reference_profile_count() -> usize {
    foundation::hala_robotics_kinematics_reference_profile_count()
}

pub fn hala_robotics_kinematics_reference_profile_at(index: usize) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_reference_profile_at(index)
}

pub fn hala_robotics_kinematics_reference_profile(reference_profile: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_reference_profile(reference_profile)
}

pub fn hala_robotics_kinematics_reference_profile_find(
    reference_profile: &str,
) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_reference_profile_find(reference_profile)
}

pub fn hala_robotics_kinematics_reference_profile_entries(
) -> &'static [HalaRoboticsKinematicsReferenceProfileEntry] {
    foundation::hala_robotics_kinematics_reference_profile_entries()
}

pub fn hala_robotics_kinematics_asset_paths() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_asset_paths()
}

pub fn hala_robotics_kinematics_asset_path_count() -> usize {
    foundation::hala_robotics_kinematics_asset_path_count()
}

pub fn hala_robotics_kinematics_asset_path_at(index: usize) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_asset_path_at(index)
}

pub fn hala_robotics_kinematics_asset_path(asset_path: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_asset_path(asset_path)
}

pub fn hala_robotics_kinematics_asset_path_find(asset_path: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_asset_path_find(asset_path)
}

pub fn hala_robotics_kinematics_hardware_evaluation_lanes() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_hardware_evaluation_lanes()
}

pub fn hala_robotics_kinematics_hardware_evaluation_lane_count() -> usize {
    foundation::hala_robotics_kinematics_hardware_evaluation_lane_count()
}

pub fn hala_robotics_kinematics_hardware_evaluation_lane_at(index: usize) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_hardware_evaluation_lane_at(index)
}

pub fn hala_robotics_kinematics_hardware_evaluation_lane(lane_id: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_hardware_evaluation_lane(lane_id)
}

pub fn hala_robotics_kinematics_hardware_evaluation_lane_find(
    lane_id: &str,
) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_hardware_evaluation_lane_find(lane_id)
}

pub fn hala_robotics_kinematics_hardware_evaluation_lane_entries(
) -> &'static [HalaRoboticsKinematicsHardwareEvaluationLaneEntry] {
    foundation::hala_robotics_kinematics_hardware_evaluation_lane_entries()
}

pub fn hala_robotics_kinematics_formal_objects() -> &'static [HalaRoboticsKinematicsFormalObject] {
    foundation::hala_robotics_kinematics_formal_objects()
}

pub fn hala_robotics_kinematics_formal_object_count() -> usize {
    foundation::hala_robotics_kinematics_formal_object_count()
}

pub fn hala_robotics_kinematics_formal_object_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    foundation::hala_robotics_kinematics_formal_object_at(index)
}

pub fn hala_robotics_kinematics_formal_asset_packs(
) -> &'static [HalaRoboticsKinematicsFormalAssetPack] {
    foundation::hala_robotics_kinematics_formal_asset_packs()
}

pub fn hala_robotics_kinematics_formal_asset_pack_count() -> usize {
    foundation::hala_robotics_kinematics_formal_asset_pack_count()
}

pub fn hala_robotics_kinematics_formal_asset_pack_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    foundation::hala_robotics_kinematics_formal_asset_pack_at(index)
}

pub fn hala_robotics_kinematics_workflow_contracts(
) -> &'static [HalaRoboticsKinematicsWorkflowContract] {
    foundation::hala_robotics_kinematics_workflow_contracts()
}

pub fn hala_robotics_kinematics_workflow_contract_count() -> usize {
    foundation::hala_robotics_kinematics_workflow_contract_count()
}

pub fn hala_robotics_kinematics_workflow_contract_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    foundation::hala_robotics_kinematics_workflow_contract_at(index)
}

pub fn hala_robotics_kinematics_acceptance_gates() -> &'static [HalaRoboticsKinematicsAcceptanceGate]
{
    foundation::hala_robotics_kinematics_acceptance_gates()
}

pub fn hala_robotics_kinematics_acceptance_gate_count() -> usize {
    foundation::hala_robotics_kinematics_acceptance_gate_count()
}

pub fn hala_robotics_kinematics_acceptance_gate_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    foundation::hala_robotics_kinematics_acceptance_gate_at(index)
}

pub fn hala_robotics_kinematics_acceptance_cases() -> &'static [HalaRoboticsKinematicsAcceptanceCase]
{
    foundation::hala_robotics_kinematics_acceptance_cases()
}

pub fn hala_robotics_kinematics_acceptance_case_count() -> usize {
    foundation::hala_robotics_kinematics_acceptance_case_count()
}

pub fn hala_robotics_kinematics_acceptance_case_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    foundation::hala_robotics_kinematics_acceptance_case_at(index)
}

pub fn hala_robotics_kinematics_template_assets() -> &'static [HalaRoboticsKinematicsTemplateAsset]
{
    foundation::hala_robotics_kinematics_template_assets()
}

pub fn hala_robotics_kinematics_template_asset_count() -> usize {
    foundation::hala_robotics_kinematics_template_asset_count()
}

pub fn hala_robotics_kinematics_template_asset_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    foundation::hala_robotics_kinematics_template_asset_at(index)
}

pub fn hala_robotics_kinematics_stage_deliverables(
) -> &'static [HalaRoboticsKinematicsStageDeliverable] {
    foundation::hala_robotics_kinematics_stage_deliverables()
}

pub fn hala_robotics_kinematics_stage_deliverable_count() -> usize {
    foundation::hala_robotics_kinematics_stage_deliverable_count()
}

pub fn hala_robotics_kinematics_stage_deliverable_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    foundation::hala_robotics_kinematics_stage_deliverable_at(index)
}

pub fn hala_robotics_kinematics_external_bridges() -> &'static [HalaRoboticsKinematicsExternalBridge]
{
    foundation::hala_robotics_kinematics_external_bridges()
}

pub fn hala_robotics_kinematics_promotion_rules() -> &'static [HalaRoboticsKinematicsPromotionRule]
{
    foundation::hala_robotics_kinematics_promotion_rules()
}

pub fn hala_robotics_kinematics_capability_contracts(
) -> &'static [HalaRoboticsKinematicsCapabilityContract] {
    foundation::hala_robotics_kinematics_capability_contracts()
}

pub fn hala_robotics_kinematics_shared_foundation_reuse_points(
) -> &'static [HalaRoboticsKinematicsSharedFoundationReusePoint] {
    foundation::hala_robotics_kinematics_shared_foundation_reuse_points()
}

pub fn hala_robotics_kinematics_workspace_entry_routes(
) -> &'static [HalaRoboticsKinematicsWorkspaceEntryRoute] {
    foundation::hala_robotics_kinematics_workspace_entry_routes()
}

pub fn hala_robotics_kinematics_workspace_entry_route_count() -> usize {
    foundation::hala_robotics_kinematics_workspace_entry_route_count()
}

pub fn hala_robotics_kinematics_workspace_entry_route_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    foundation::hala_robotics_kinematics_workspace_entry_route_at(index)
}

pub fn hala_robotics_kinematics_workspace_handoffs(
) -> &'static [HalaRoboticsKinematicsWorkspaceHandoff] {
    foundation::hala_robotics_kinematics_workspace_handoffs()
}

pub fn hala_robotics_kinematics_workspace_handoff_count() -> usize {
    foundation::hala_robotics_kinematics_workspace_handoff_count()
}

pub fn hala_robotics_kinematics_workspace_handoff_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    foundation::hala_robotics_kinematics_workspace_handoff_at(index)
}

pub fn hala_robotics_kinematics_foundation_backflow_targets() -> &'static [&'static str] {
    foundation::hala_robotics_kinematics_foundation_backflow_targets()
}

pub fn hala_robotics_kinematics_foundation_backflow_target_count() -> usize {
    foundation::hala_robotics_kinematics_foundation_backflow_target_count()
}

pub fn hala_robotics_kinematics_foundation_backflow_target_at(
    index: usize,
) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_foundation_backflow_target_at(index)
}

pub fn hala_robotics_kinematics_foundation_backflow_target(target: &str) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_foundation_backflow_target(target)
}

pub fn hala_robotics_kinematics_foundation_backflow_target_find(
    target: &str,
) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_foundation_backflow_target_find(target)
}

pub fn hala_robotics_kinematics_foundation_backflow_target_entries(
) -> &'static [HalaRoboticsKinematicsBackflowTargetEntry] {
    foundation::hala_robotics_kinematics_foundation_backflow_target_entries()
}

pub fn hala_robotics_kinematics_public_sample_contracts(
) -> &'static [HalaRoboticsKinematicsPublicSampleContract] {
    foundation::hala_robotics_kinematics_public_sample_contracts()
}

pub fn hala_robotics_kinematics_public_sample_contract_count() -> usize {
    foundation::hala_robotics_kinematics_public_sample_contract_count()
}

pub fn hala_robotics_kinematics_public_sample_contract_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    foundation::hala_robotics_kinematics_public_sample_contract_at(index)
}

pub fn hala_robotics_kinematics_public_sample_inventory(
) -> &'static [HalaRoboticsKinematicsPublicSampleInventory] {
    foundation::hala_robotics_kinematics_public_sample_inventory()
}

pub fn hala_robotics_kinematics_public_sample_inventory_count() -> usize {
    foundation::hala_robotics_kinematics_public_sample_inventory_count()
}

pub fn hala_robotics_kinematics_public_sample_inventory_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    foundation::hala_robotics_kinematics_public_sample_inventory_at(index)
}

pub fn hala_robotics_kinematics_public_sample_packages(
) -> &'static [HalaRoboticsKinematicsPublicSamplePackage] {
    foundation::hala_robotics_kinematics_public_sample_packages()
}

pub fn hala_robotics_kinematics_public_sample_package_count() -> usize {
    foundation::hala_robotics_kinematics_public_sample_package_count()
}

pub fn hala_robotics_kinematics_public_sample_package_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    foundation::hala_robotics_kinematics_public_sample_package_at(index)
}

pub fn hala_robotics_kinematics_public_sample_package(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    foundation::hala_robotics_kinematics_public_sample_package(sample_id)
}

pub fn hala_robotics_kinematics_public_sample_package_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSamplePackage> {
    foundation::hala_robotics_kinematics_public_sample_package_find(sample_id)
}

pub fn hala_robotics_kinematics_sample_bundles() -> &'static [HalaRoboticsKinematicsSampleBundle] {
    foundation::hala_robotics_kinematics_sample_bundles()
}

pub fn hala_robotics_kinematics_shared_foundation_alignment(
) -> &'static [HalaRoboticsKinematicsAlignmentEntry] {
    foundation::hala_robotics_kinematics_shared_foundation_alignment()
}

pub fn hala_robotics_kinematics_reference_alignment_entries(
) -> &'static [HalaRoboticsKinematicsAlignmentEntry] {
    foundation::hala_robotics_kinematics_reference_alignment_entries()
}

pub fn hala_robotics_kinematics_external_bridge_policy(
) -> HalaRoboticsKinematicsExternalBridgePolicy {
    foundation::hala_robotics_kinematics_external_bridge_policy()
}

pub fn hala_robotics_kinematics_performance_baseline() -> HalaRoboticsKinematicsPerformanceBaseline
{
    foundation::hala_robotics_kinematics_performance_baseline()
}

pub fn hala_robotics_kinematics_hardware_promotion_profile(
) -> HalaRoboticsKinematicsHardwarePromotionProfile {
    foundation::hala_robotics_kinematics_hardware_promotion_profile()
}

pub fn hala_robotics_kinematics_hardware_promotion_lanes(
) -> &'static [HalaRoboticsKinematicsHardwarePromotionLane] {
    foundation::hala_robotics_kinematics_hardware_promotion_lanes()
}

pub fn hala_robotics_kinematics_hardware_promotion_lane(
    lane_id: &str,
) -> Option<&'static HalaRoboticsKinematicsHardwarePromotionLane> {
    foundation::hala_robotics_kinematics_hardware_promotion_lane(lane_id)
}

pub fn hala_robotics_kinematics_hardware_promotion_lane_find(
    lane_id: &str,
) -> Option<&'static HalaRoboticsKinematicsHardwarePromotionLane> {
    foundation::hala_robotics_kinematics_hardware_promotion_lane_find(lane_id)
}

pub fn hala_robotics_kinematics_bridge_exit_plan() -> HalaRoboticsKinematicsBridgeExitPlan {
    foundation::hala_robotics_kinematics_bridge_exit_plan()
}

pub fn hala_robotics_kinematics_result_interpretation(
) -> HalaRoboticsKinematicsResultInterpretation {
    foundation::hala_robotics_kinematics_result_interpretation()
}

pub fn hala_robotics_kinematics_diagnostic_tag(diagnostic_bit: u32) -> Option<&'static str> {
    foundation::hala_robotics_kinematics_diagnostic_tag(diagnostic_bit)
}

pub fn hala_robotics_kinematics_asset_documents() -> &'static [HalaRoboticsKinematicsAssetDocument]
{
    foundation::hala_robotics_kinematics_asset_documents()
}

pub fn hala_robotics_kinematics_asset_document_count() -> usize {
    foundation::hala_robotics_kinematics_asset_document_count()
}

pub fn hala_robotics_kinematics_asset_document_at(
    index: usize,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    foundation::hala_robotics_kinematics_asset_document_at(index)
}

pub fn hala_robotics_kinematics_formal_object(
    object_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    foundation::hala_robotics_kinematics_formal_object(object_id)
}
pub fn hala_robotics_kinematics_formal_object_find(
    object_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalObject> {
    foundation::hala_robotics_kinematics_formal_object_find(object_id)
}

pub fn hala_robotics_kinematics_formal_asset_pack(
    pack_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    foundation::hala_robotics_kinematics_formal_asset_pack(pack_id)
}
pub fn hala_robotics_kinematics_formal_asset_pack_find(
    pack_id: &str,
) -> Option<&'static HalaRoboticsKinematicsFormalAssetPack> {
    foundation::hala_robotics_kinematics_formal_asset_pack_find(pack_id)
}

pub fn hala_robotics_kinematics_workflow_contract(
    workflow_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    foundation::hala_robotics_kinematics_workflow_contract(workflow_id)
}
pub fn hala_robotics_kinematics_workflow_contract_find(
    workflow_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkflowContract> {
    foundation::hala_robotics_kinematics_workflow_contract_find(workflow_id)
}

pub fn hala_robotics_kinematics_acceptance_gate(
    gate_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    foundation::hala_robotics_kinematics_acceptance_gate(gate_id)
}
pub fn hala_robotics_kinematics_acceptance_gate_find(
    gate_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceGate> {
    foundation::hala_robotics_kinematics_acceptance_gate_find(gate_id)
}

pub fn hala_robotics_kinematics_acceptance_case(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    foundation::hala_robotics_kinematics_acceptance_case(case_id)
}
pub fn hala_robotics_kinematics_acceptance_case_find(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAcceptanceCase> {
    foundation::hala_robotics_kinematics_acceptance_case_find(case_id)
}

pub fn hala_robotics_kinematics_template_asset(
    template_id: &str,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    foundation::hala_robotics_kinematics_template_asset(template_id)
}
pub fn hala_robotics_kinematics_template_asset_find(
    template_id: &str,
) -> Option<&'static HalaRoboticsKinematicsTemplateAsset> {
    foundation::hala_robotics_kinematics_template_asset_find(template_id)
}

pub fn hala_robotics_kinematics_stage_deliverable(
    deliverable_id: &str,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    foundation::hala_robotics_kinematics_stage_deliverable(deliverable_id)
}
pub fn hala_robotics_kinematics_stage_deliverable_find(
    deliverable_id: &str,
) -> Option<&'static HalaRoboticsKinematicsStageDeliverable> {
    foundation::hala_robotics_kinematics_stage_deliverable_find(deliverable_id)
}

pub fn hala_robotics_kinematics_external_bridge(
    bridge_id: &str,
) -> Option<&'static HalaRoboticsKinematicsExternalBridge> {
    foundation::hala_robotics_kinematics_external_bridge(bridge_id)
}
pub fn hala_robotics_kinematics_external_bridge_find(
    bridge_id: &str,
) -> Option<&'static HalaRoboticsKinematicsExternalBridge> {
    foundation::hala_robotics_kinematics_external_bridge_find(bridge_id)
}

pub fn hala_robotics_kinematics_promotion_rule(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPromotionRule> {
    foundation::hala_robotics_kinematics_promotion_rule(capability_id)
}
pub fn hala_robotics_kinematics_promotion_rule_find(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPromotionRule> {
    foundation::hala_robotics_kinematics_promotion_rule_find(capability_id)
}

pub fn hala_robotics_kinematics_capability_contract(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsCapabilityContract> {
    foundation::hala_robotics_kinematics_capability_contract(capability_id)
}
pub fn hala_robotics_kinematics_capability_contract_find(
    capability_id: &str,
) -> Option<&'static HalaRoboticsKinematicsCapabilityContract> {
    foundation::hala_robotics_kinematics_capability_contract_find(capability_id)
}

pub fn hala_robotics_kinematics_shared_foundation_reuse_point(
    reuse_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSharedFoundationReusePoint> {
    foundation::hala_robotics_kinematics_shared_foundation_reuse_point(reuse_id)
}
pub fn hala_robotics_kinematics_shared_foundation_reuse_point_find(
    reuse_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSharedFoundationReusePoint> {
    foundation::hala_robotics_kinematics_shared_foundation_reuse_point_find(reuse_id)
}

pub fn hala_robotics_kinematics_workspace_entry_route(
    route_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    foundation::hala_robotics_kinematics_workspace_entry_route(route_id)
}
pub fn hala_robotics_kinematics_workspace_entry_route_find(
    route_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceEntryRoute> {
    foundation::hala_robotics_kinematics_workspace_entry_route_find(route_id)
}

pub fn hala_robotics_kinematics_workspace_handoff(
    handoff_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    foundation::hala_robotics_kinematics_workspace_handoff(handoff_id)
}

pub fn hala_robotics_kinematics_workspace_handoff_find(
    handoff_id: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    foundation::hala_robotics_kinematics_workspace_handoff_find(handoff_id)
}

pub fn hala_robotics_kinematics_workspace_handoff_for_target(
    target: &str,
) -> Option<&'static HalaRoboticsKinematicsWorkspaceHandoff> {
    foundation::hala_robotics_kinematics_workspace_handoff_for_target(target)
}

pub fn hala_robotics_kinematics_workspace_handoff_ready(
    handoff: &HalaRoboticsKinematicsWorkspaceHandoff,
) -> bool {
    foundation::hala_robotics_kinematics_workspace_handoff_ready(handoff)
}

pub fn hala_robotics_kinematics_public_sample_contract(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    foundation::hala_robotics_kinematics_public_sample_contract(sample_id)
}
pub fn hala_robotics_kinematics_public_sample_contract_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleContract> {
    foundation::hala_robotics_kinematics_public_sample_contract_find(sample_id)
}

pub fn hala_robotics_kinematics_public_sample_inventory_entry(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    foundation::hala_robotics_kinematics_public_sample_inventory_entry(sample_id)
}
pub fn hala_robotics_kinematics_public_sample_inventory_find(
    sample_id: &str,
) -> Option<&'static HalaRoboticsKinematicsPublicSampleInventory> {
    foundation::hala_robotics_kinematics_public_sample_inventory_find(sample_id)
}

pub fn hala_robotics_kinematics_sample_bundle(
    case_id: &str,
) -> Option<&'static HalaRoboticsKinematicsSampleBundle> {
    foundation::hala_robotics_kinematics_sample_bundle(case_id)
}

pub fn hala_robotics_kinematics_asset_document(
    asset_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    foundation::hala_robotics_kinematics_asset_document(asset_id)
}
pub fn hala_robotics_kinematics_asset_document_find(
    asset_id: &str,
) -> Option<&'static HalaRoboticsKinematicsAssetDocument> {
    foundation::hala_robotics_kinematics_asset_document_find(asset_id)
}

pub fn hala_robotics_kinematics_sample_teaching() -> &'static HalaRoboticsKinematicsSampleBundle {
    foundation::hala_robotics_kinematics_sample_teaching()
}

pub fn hala_robotics_kinematics_sample_planning_control(
) -> &'static HalaRoboticsKinematicsSampleBundle {
    foundation::hala_robotics_kinematics_sample_planning_control()
}

pub fn hala_robotics_kinematics_sample_dynamics() -> &'static HalaRoboticsKinematicsSampleBundle {
    foundation::hala_robotics_kinematics_sample_dynamics()
}

pub fn hala_robotics_kinematics_sample_sensor_loading(
) -> &'static HalaRoboticsKinematicsSampleBundle {
    foundation::hala_robotics_kinematics_sample_sensor_loading()
}

pub fn hala_robotics_kinematics_foundation_freeze_ready() -> bool {
    foundation::hala_robotics_kinematics_foundation_freeze_ready()
}

// ── Quaternion ──

#[derive(Clone, Copy, Debug)]
pub struct Quaternion {
    pub w: f64,
    pub x: f64,
    pub y: f64,
    pub z: f64,
}

impl Quaternion {
    pub fn identity() -> Self {
        Quaternion {
            w: 1.0,
            x: 0.0,
            y: 0.0,
            z: 0.0,
        }
    }
    pub fn from_axis_angle(axis: [f64; 3], angle: f64) -> Self {
        let half = angle / 2.0;
        let s = half.sin();
        let n = (axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]).sqrt();
        if n < 1e-15 {
            return Self::identity();
        }
        Quaternion {
            w: half.cos(),
            x: axis[0] / n * s,
            y: axis[1] / n * s,
            z: axis[2] / n * s,
        }
    }
    pub fn norm(&self) -> f64 {
        (self.w * self.w + self.x * self.x + self.y * self.y + self.z * self.z).sqrt()
    }
    pub fn normalize(&self) -> Self {
        let n = self.norm();
        Quaternion {
            w: self.w / n,
            x: self.x / n,
            y: self.y / n,
            z: self.z / n,
        }
    }
    pub fn conjugate(&self) -> Self {
        Quaternion {
            w: self.w,
            x: -self.x,
            y: -self.y,
            z: -self.z,
        }
    }
    pub fn mul(&self, q: &Quaternion) -> Quaternion {
        Quaternion {
            w: self.w * q.w - self.x * q.x - self.y * q.y - self.z * q.z,
            x: self.w * q.x + self.x * q.w + self.y * q.z - self.z * q.y,
            y: self.w * q.y - self.x * q.z + self.y * q.w + self.z * q.x,
            z: self.w * q.z + self.x * q.y - self.y * q.x + self.z * q.w,
        }
    }
    pub fn rotate_point(&self, p: [f64; 3]) -> [f64; 3] {
        let qp = Quaternion {
            w: 0.0,
            x: p[0],
            y: p[1],
            z: p[2],
        };
        let r = self.mul(&qp).mul(&self.conjugate());
        [r.x, r.y, r.z]
    }
    pub fn to_rotation_matrix(&self) -> [[f64; 3]; 3] {
        let Quaternion { w, x, y, z } = self.normalize();
        [
            [
                1.0 - 2.0 * (y * y + z * z),
                2.0 * (x * y - w * z),
                2.0 * (x * z + w * y),
            ],
            [
                2.0 * (x * y + w * z),
                1.0 - 2.0 * (x * x + z * z),
                2.0 * (y * z - w * x),
            ],
            [
                2.0 * (x * z - w * y),
                2.0 * (y * z + w * x),
                1.0 - 2.0 * (x * x + y * y),
            ],
        ]
    }
    pub fn slerp(&self, other: &Quaternion, t: f64) -> Quaternion {
        let mut dot = self.w * other.w + self.x * other.x + self.y * other.y + self.z * other.z;
        let other = if dot < 0.0 {
            dot = -dot;
            Quaternion {
                w: -other.w,
                x: -other.x,
                y: -other.y,
                z: -other.z,
            }
        } else {
            *other
        };
        if dot > 0.9995 {
            return Quaternion {
                w: self.w + t * (other.w - self.w),
                x: self.x + t * (other.x - self.x),
                y: self.y + t * (other.y - self.y),
                z: self.z + t * (other.z - self.z),
            }
            .normalize();
        }
        let theta0 = dot.acos();
        let theta = theta0 * t;
        let s1 = (theta0 - theta).sin() / theta0.sin();
        let s2 = theta.sin() / theta0.sin();
        Quaternion {
            w: s1 * self.w + s2 * other.w,
            x: s1 * self.x + s2 * other.x,
            y: s1 * self.y + s2 * other.y,
            z: s1 * self.z + s2 * other.z,
        }
    }
}

// ── Rotation matrices ──

pub fn rot_x(angle: f64) -> [[f64; 3]; 3] {
    let (c, s) = (angle.cos(), angle.sin());
    [[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]]
}
pub fn rot_y(angle: f64) -> [[f64; 3]; 3] {
    let (c, s) = (angle.cos(), angle.sin());
    [[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]]
}
pub fn rot_z(angle: f64) -> [[f64; 3]; 3] {
    let (c, s) = (angle.cos(), angle.sin());
    [[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]]
}

// ── Homogeneous transforms ──

pub type Transform4x4 = [[f64; 4]; 4];

pub fn identity4() -> Transform4x4 {
    let mut t = [[0.0; 4]; 4];
    for i in 0..4 {
        t[i][i] = 1.0;
    }
    t
}

pub fn mul4x4(a: &Transform4x4, b: &Transform4x4) -> Transform4x4 {
    let mut r = [[0.0; 4]; 4];
    for i in 0..4 {
        for j in 0..4 {
            for k in 0..4 {
                r[i][j] += a[i][k] * b[k][j];
            }
        }
    }
    r
}

// ── DH parameters ──

#[derive(Clone, Debug)]
pub struct DHParam {
    pub a: f64,
    pub alpha: f64,
    pub d: f64,
    pub theta_offset: f64,
}

pub fn dh_transform(param: &DHParam, theta: f64) -> Transform4x4 {
    let t = theta + param.theta_offset;
    let (ct, st) = (t.cos(), t.sin());
    let (ca, sa) = (param.alpha.cos(), param.alpha.sin());
    [
        [ct, -st * ca, st * sa, param.a * ct],
        [st, ct * ca, -ct * sa, param.a * st],
        [0.0, sa, ca, param.d],
        [0.0, 0.0, 0.0, 1.0],
    ]
}

pub fn forward_kinematics(params: &[DHParam], joint_angles: &[f64]) -> Transform4x4 {
    let mut t = identity4();
    for (i, param) in params.iter().enumerate() {
        let theta = if i < joint_angles.len() {
            joint_angles[i]
        } else {
            0.0
        };
        t = mul4x4(&t, &dh_transform(param, theta));
    }
    t
}

pub fn jacobian(params: &[DHParam], joint_angles: &[f64], eps: f64) -> Vec<Vec<f64>> {
    let n = joint_angles.len();
    let t0 = forward_kinematics(params, joint_angles);
    let pos0 = [t0[0][3], t0[1][3], t0[2][3]];
    let mut jac = vec![vec![0.0; n]; 3];
    for j in 0..n {
        let mut q = joint_angles.to_vec();
        q[j] += eps;
        let t1 = forward_kinematics(params, &q);
        for i in 0..3 {
            jac[i][j] = (t1[i][3] - pos0[i]) / eps;
        }
    }
    jac
}

// ── Path planning (RRT) ──

pub struct RRTConfig {
    pub step_size: f64,
    pub max_iter: usize,
    pub goal_threshold: f64,
}

pub fn rrt_2d(
    start: [f64; 2],
    goal: [f64; 2],
    bounds: ([f64; 2], [f64; 2]),
    obstacles: &[([f64; 2], f64)],
    config: &RRTConfig,
    seed: u64,
) -> Option<Vec<[f64; 2]>> {
    let mut rng_state = seed.wrapping_add(1);
    let mut rng = || -> f64 {
        rng_state ^= rng_state << 13;
        rng_state ^= rng_state >> 7;
        rng_state ^= rng_state << 17;
        (rng_state >> 11) as f64 / (1u64 << 53) as f64
    };
    let mut tree: Vec<([f64; 2], Option<usize>)> = vec![(start, None)];

    for _ in 0..config.max_iter {
        let sample = if rng() < 0.1 {
            goal
        } else {
            [
                bounds.0[0] + rng() * (bounds.1[0] - bounds.0[0]),
                bounds.0[1] + rng() * (bounds.1[1] - bounds.0[1]),
            ]
        };
        let nearest_idx = tree
            .iter()
            .enumerate()
            .min_by(|(_, a), (_, b)| {
                dist2d(&a.0, &sample)
                    .partial_cmp(&dist2d(&b.0, &sample))
                    .unwrap()
            })
            .map(|(i, _)| i)
            .unwrap();
        let nearest = tree[nearest_idx].0;
        let d = dist2d(&nearest, &sample);
        let step = if d < config.step_size {
            1.0
        } else {
            config.step_size / d
        };
        let new_point = [
            nearest[0] + step * (sample[0] - nearest[0]),
            nearest[1] + step * (sample[1] - nearest[1]),
        ];
        // Check collision
        let collision = obstacles
            .iter()
            .any(|&(center, radius)| dist2d(&new_point, &center) < radius);
        if collision {
            continue;
        }
        tree.push((new_point, Some(nearest_idx)));
        if dist2d(&new_point, &goal) < config.goal_threshold {
            // Reconstruct path
            let mut path = vec![new_point];
            let mut idx = tree.len() - 1;
            while let Some(parent) = tree[idx].1 {
                path.push(tree[parent].0);
                idx = parent;
            }
            path.reverse();
            return Some(path);
        }
    }
    None
}

fn dist2d(a: &[f64; 2], b: &[f64; 2]) -> f64 {
    ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2)).sqrt()
}

// ── Trajectory generation ──

pub fn trapezoidal_profile(
    q0: f64,
    qf: f64,
    v_max: f64,
    a_max: f64,
    dt: f64,
) -> Vec<(f64, f64, f64)> {
    let d = qf - q0;
    let sign = d.signum();
    let d = d.abs();
    let t_acc = v_max / a_max;
    let d_acc = 0.5 * a_max * t_acc * t_acc;
    let (t_acc, t_cruise) = if 2.0 * d_acc > d {
        let ta = (d / a_max).sqrt();
        (ta, 0.0)
    } else {
        (t_acc, (d - 2.0 * d_acc) / v_max)
    };
    let t_total = 2.0 * t_acc + t_cruise;
    let mut result = Vec::new();
    let mut t = 0.0;
    while t <= t_total {
        let (pos, vel, acc) = if t < t_acc {
            (0.5 * a_max * t * t, a_max * t, a_max)
        } else if t < t_acc + t_cruise {
            let dt2 = t - t_acc;
            (
                d_acc.min(0.5 * d) + v_max.min(a_max * t_acc) * dt2,
                v_max.min(a_max * t_acc),
                0.0,
            )
        } else {
            let dt2 = t - t_acc - t_cruise;
            let v = v_max.min(a_max * t_acc);
            (
                d - 0.5 * a_max * (t_total - t).powi(2),
                v - a_max * dt2,
                -a_max,
            )
        };
        result.push((q0 + sign * pos, sign * vel, sign * acc));
        t += dt;
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::f64::consts::PI;

    #[test]
    fn test_quaternion_identity() {
        let q = Quaternion::identity();
        let p = q.rotate_point([1.0, 0.0, 0.0]);
        assert!((p[0] - 1.0).abs() < 1e-10);
    }
    #[test]
    fn test_slerp() {
        let q1 = Quaternion::identity();
        let q2 = Quaternion::from_axis_angle([0.0, 0.0, 1.0], PI / 2.0);
        let qm = q1.slerp(&q2, 0.5);
        assert!((qm.norm() - 1.0).abs() < 1e-10);
    }

    #[test]
    fn test_robotics_kinematics_foundation_packet() {
        let packet = hala_robotics_kinematics_foundation_packet();
        let contracts = hala_robotics_kinematics_foundation_contracts();
        let readiness = hala_robotics_kinematics_foundation_readiness();
        let workspace = hala_robotics_kinematics_workspace_entry();
        let stage_manifest = hala_robotics_kinematics_stage_manifest();
        let assets = hala_robotics_kinematics_assets();
        let performance_baseline = hala_robotics_kinematics_performance_baseline();
        let hardware_promotion = hala_robotics_kinematics_hardware_promotion_profile();
        let bridge_exit = hala_robotics_kinematics_bridge_exit_plan();
        let result_interpretation = hala_robotics_kinematics_result_interpretation();
        let dynamics_template_path =
            "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json";
        let legacy_dynamics_template_path =
            "rsrc/hala-robotics/templates/robotics_kinematics_planning_control_template.json";

        assert_eq!(packet, contracts);
        assert_eq!(packet.packet, HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET);
        assert_eq!(
            packet.version_semantics,
            HALA_ROBOTICS_KINEMATICS_VERSION_TAG
        );
        assert_eq!(packet.stage, HalaRoboticsKinematicsStage::FoundationFreeze);
        assert_eq!(packet.stage_manifest, stage_manifest);
        assert_eq!(
            stage_manifest.object_level,
            HalaRoboticsKinematicsCommitmentLevel::PublicMainline
        );
        assert_eq!(
            stage_manifest.inverse_kinematics_level,
            HalaRoboticsKinematicsCommitmentLevel::InternalOnly
        );
        assert_eq!(
            stage_manifest.avx2_batch_level,
            HalaRoboticsKinematicsCommitmentLevel::InternalValidation
        );
        assert_eq!(packet.frozen_objects.len(), 4);
        assert_eq!(packet.public_capabilities.len(), 14);
        assert_eq!(packet.internal_validation_capabilities.len(), 7);
        assert_eq!(packet.capability_contracts.len(), 25);
        assert_eq!(packet.public_capabilities[12], "kinematics_workspace_handoffs");
        assert_eq!(packet.formal_objects.len(), 4);
        assert_eq!(packet.formal_asset_packs.len(), 3);
        assert_eq!(packet.workflows.len(), 3);
        assert_eq!(packet.acceptance_gates.len(), 5);
        assert_eq!(packet.acceptance_cases.len(), 3);
        assert_eq!(packet.template_assets.len(), 5);
        assert_eq!(packet.stage_deliverables.len(), 7);
        assert_eq!(packet.external_bridges.len(), 3);
        assert_eq!(packet.promotion_rules.len(), 4);
        assert_eq!(packet.shared_foundation_reuse_points.len(), 4);
        assert_eq!(packet.public_sample_contracts.len(), 3);
        assert_eq!(packet.public_sample_inventory.len(), 3);
        assert_eq!(packet.workspace_entry_routes.len(), 3);
        assert_eq!(packet.runtime_alignment.len(), 5);
        assert_eq!(packet.integration_targets.len(), 3);
        assert_eq!(packet.reference_profiles.len(), 3);
        assert_eq!(packet.foundation_backflow_targets.len(), 4);
        assert_eq!(packet.shared_foundation_alignment.len(), 5);
        assert_eq!(packet.reference_alignment.len(), 3);
        assert_eq!(packet.result_interpretation, result_interpretation);
        assert_eq!(packet.asset_paths.len(), 11);
        assert_eq!(packet.hardware_evaluation_lanes.len(), 4);
        assert_eq!(
            readiness.current_stage,
            HalaRoboticsKinematicsStage::FoundationFreeze
        );
        assert_eq!(
            readiness.promotion_target,
            HalaRoboticsKinematicsStage::FirstBatchUsableCapability
        );
        assert_eq!(readiness.gate_ids.len(), 10);
        assert_eq!(readiness.gate_statuses.len(), readiness.gate_ids.len());
        assert_eq!(readiness.gate_ids[0], "formal_object_coverage");
        assert!(readiness.gate_statuses.iter().all(|passed| *passed));
        assert!(readiness.blocking_items.is_empty());
        assert!(readiness.promotion_ready);
        assert!(readiness.min_condition_estimate >= 0.10);
        assert!((readiness.min_performance_score - 1.0).abs() < 1e-12);
        assert_eq!(
            workspace.entry_id,
            HALA_ROBOTICS_KINEMATICS_WORKSPACE_ENTRY_ID
        );
        assert_eq!(workspace.foundation_packet, packet);
        assert_eq!(workspace.stage_manifest, stage_manifest);
        assert_eq!(workspace.readiness, readiness);
        assert_eq!(workspace.result_interpretation, result_interpretation);
        assert_eq!(workspace.route_contracts.len(), 3);
        assert_eq!(workspace.workspace_handoffs.len(), 3);
        assert_eq!(workspace.public_sample_contracts.len(), 3);
        assert_eq!(workspace.public_sample_inventory.len(), 3);
        assert_eq!(workspace.public_sample_packages.len(), 3);
        assert_eq!(workspace.public_sample_assets.len(), 3);
        assert_eq!(workspace.template_assets.len(), 3);
        assert_eq!(workspace.template_assets[2], dynamics_template_path);
        assert_eq!(
            workspace.workspace_handoffs[0].route_id,
            workspace.route_contracts[0].route_id
        );
        assert_eq!(
            workspace.workspace_handoffs[0].public_sample_ids,
            &[
                "robotics_kinematics_teaching_case_v1",
                "robotics_kinematics_dynamics_case_v1",
                "robotics_kinematics_sensor_case_v1",
            ]
        );
        assert!(workspace
            .workspace_handoffs
            .iter()
            .all(|handoff| handoff.ready_for_freeze));
        assert_eq!(hala_robotics_kinematics_public_sample_inventory().len(), 3);
        assert_eq!(hala_robotics_kinematics_public_sample_packages().len(), 3);
        assert_eq!(hala_robotics_kinematics_asset_documents().len(), 11);
        assert_eq!(
            hala_robotics_kinematics_asset_documents()[3].asset_id,
            "sample_planning_control"
        );
        assert_eq!(packet.asset_paths[7], dynamics_template_path);
        assert_eq!(
            assets.get("sample_planning_control"),
            Some(&HALA_ROBOTICS_KINEMATICS_SAMPLE_DYNAMICS_JSON)
        );
        assert_eq!(assets.get("sample_dynamics"), None);
        assert_eq!(
            hala_robotics_kinematics_template_asset("robotics_kinematics_dynamics_replay")
                .unwrap()
                .asset_path,
            dynamics_template_path
        );
        assert_eq!(
            assets.get("template_planning_control"),
            Some(&HALA_ROBOTICS_KINEMATICS_TEMPLATE_DYNAMICS_REPLAY_JSON)
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document("template_planning_control")
                .unwrap()
                .asset_path,
            dynamics_template_path
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document("sample_planning_control"),
            hala_robotics_kinematics_asset_document("sample_dynamics")
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document("sample_planning_control")
                .unwrap()
                .asset_path,
            "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json"
        );
        assert!(!contracts
            .asset_paths
            .iter()
            .any(|path| *path == legacy_dynamics_template_path));
        assert!(!workspace
            .template_assets
            .iter()
            .any(|path| *path == legacy_dynamics_template_path));
        assert_eq!(
            hala_robotics_kinematics_public_sample_packages()[1].scenario_package_path,
            "robotics/regression-samples/dynamics_replay_3r"
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_inventory()[0].sample_name,
            "teaching_planar_2r"
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_inventory_entry(
                "robotics_kinematics_sensor_case_v1"
            )
            .unwrap()
            .cache_package_path,
            "robotics/planning-cache/sensor_mount_rp"
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document("hardware_promotion")
                .unwrap()
                .asset_path,
            "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json"
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object("pose_record")
                .unwrap()
                .asset_path,
            "planning_and_perception_cache_package/pose_record"
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract("scene_asset_and_sensor_loading")
                .unwrap()
                .outputs[1],
            "industry_scene_and_regression_package"
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case("robotics_kinematics_sensor_case_v1")
                .unwrap()
                .sample_name,
            "sensor_mount_rp"
        );
        assert_eq!(
            hala_robotics_kinematics_capability_contract("formal_kinematics_object").unwrap(),
            &HalaRoboticsKinematicsCapabilityContract {
                capability_id: "formal_kinematics_object",
                commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
                public_contract: true,
                internal_only: false,
                validation_only: false,
                current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
                promotion_target_stage: None,
                promotion_target_commitment: None,
                promotion_condition: "",
            }
        );
        assert_eq!(
            hala_robotics_kinematics_capability_contract("inverse_kinematics").unwrap(),
            &HalaRoboticsKinematicsCapabilityContract {
                capability_id: "inverse_kinematics",
                commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalOnly,
                public_contract: false,
                internal_only: true,
                validation_only: false,
                current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
                promotion_target_stage: Some(
                    HalaRoboticsKinematicsStage::FirstBatchUsableCapability
                ),
                promotion_target_commitment: Some(
                    HalaRoboticsKinematicsCommitmentLevel::PublicMainline
                ),
                promotion_condition: "promote only after frozen objects, public samples, and report interpretation stay stable across long-term regression",
            }
        );
        assert_eq!(
            hala_robotics_kinematics_capability_contract("kinematics_workspace_handoffs")
                .unwrap(),
            &HalaRoboticsKinematicsCapabilityContract {
                capability_id: "kinematics_workspace_handoffs",
                commitment_level: HalaRoboticsKinematicsCommitmentLevel::PublicMainline,
                public_contract: true,
                internal_only: false,
                validation_only: false,
                current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
                promotion_target_stage: None,
                promotion_target_commitment: None,
                promotion_condition: "",
            }
        );
        assert_eq!(
            hala_robotics_kinematics_capability_contract("external_bridge_exit_plan").unwrap(),
            &HalaRoboticsKinematicsCapabilityContract {
                capability_id: "external_bridge_exit_plan",
                commitment_level: HalaRoboticsKinematicsCommitmentLevel::InternalValidation,
                public_contract: false,
                internal_only: false,
                validation_only: true,
                current_stage: HalaRoboticsKinematicsStage::FoundationFreeze,
                promotion_target_stage: None,
                promotion_target_commitment: None,
                promotion_condition: "",
            }
        );
        assert!(hala_robotics_kinematics_capability_contract("missing_capability").is_none());
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable("foundation_workspace_entry")
                .unwrap()
                .asset_path,
            "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json"
        );
        assert_eq!(
            hala_robotics_kinematics_external_bridge("ros2_workflow_reference_bridge")
                .unwrap()
                .upstream,
            "ROS 2"
        );
        assert_eq!(
            hala_robotics_kinematics_promotion_rule("inverse_kinematics")
                .unwrap()
                .target_stage,
            HalaRoboticsKinematicsStage::FirstBatchUsableCapability
        );
        assert_eq!(
            hala_robotics_kinematics_shared_foundation_reuse_point(
                "kinematics_runtime_diagnostic_reuse"
            )
            .unwrap()
            .writeback_target,
            "doc02.runtime.error_model"
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_entry_route(
                "robotics.kinematics.task_scheduler_entry"
            )
            .unwrap()
            .target,
            "task_scheduler"
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_contract("robotics_kinematics_sensor_case_v1")
                .unwrap()
                .cache_package_path,
            "robotics/planning-cache/sensor_mount_rp"
        );
        assert_eq!(
            hala_robotics_kinematics_shared_foundation_alignment()[0].value,
            "runtime.error_model"
        );
        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_entries()[1].value,
            "runtime.diagnostic_tags"
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target_entries()[1].value,
            "task_scheduler"
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile_entries()[0].value,
            "ros2_workflow_reference"
        );
        assert_eq!(
            hala_robotics_kinematics_foundation_backflow_target_entries()[3].value,
            "doc02.numeric.special_function_core"
        );
        assert_eq!(
            hala_robotics_kinematics_reference_alignment_entries()[2].value,
            "Isaac Sim"
        );
        assert_eq!(
            hala_robotics_kinematics_hardware_evaluation_lane_entries()[2].value,
            "avx512_collision_batch"
        );
        assert_eq!(
            hala_robotics_kinematics_external_bridge_policy().ros2_scope,
            "workflow_reference_only"
        );
        assert_eq!(
            result_interpretation.condition_metric_id,
            HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID
        );
        assert_eq!(result_interpretation.condition_estimate_range, (0.0, 1.0));
        assert!((result_interpretation.condition_low_warning_threshold - 0.12).abs() < 1e-12);
        assert!(result_interpretation
            .condition_estimate_note
            .contains("condition_estimate"));
        assert_eq!(
            performance_baseline.profile_id,
            "foundation_frozen_cpu_baseline"
        );
        assert_eq!(
            performance_baseline.stage,
            HalaRoboticsKinematicsStage::FoundationFreeze
        );
        assert_eq!(performance_baseline.coverage.len(), 3);
        assert_eq!(performance_baseline.coverage[2], "sensor_mount_rp");
        assert_eq!(
            hardware_promotion.profile_id,
            "hardware_promotion_evaluation"
        );
        assert_eq!(
            hardware_promotion.stage,
            HalaRoboticsKinematicsStage::PerformanceClosure
        );
        assert_eq!(
            hardware_promotion.reference_lane,
            "self_hosted_c11_reference"
        );
        assert_eq!(hala_robotics_kinematics_hardware_promotion_lanes().len(), 3);
        assert_eq!(
            hala_robotics_kinematics_hardware_promotion_lane("avx2_batch_forward_kinematics")
                .unwrap()
                .commitment_level,
            HalaRoboticsKinematicsCommitmentLevel::InternalValidation
        );
        assert_eq!(
            bridge_exit.plan_id,
            "robotics_kinematics_external_reference_exit"
        );
        assert_eq!(bridge_exit.references[2], "Isaac Sim");
        assert!(bridge_exit
            .replacement_plan
            .contains("self-owned implementations"));
        assert_eq!(
            hala_robotics_kinematics_diagnostic_tag(1u32 << 9),
            Some("robotics.kinematics.runtime_budget_exceeded")
        );
        assert_eq!(
            hala_robotics_kinematics_diagnostic_tag(1u32 << 10),
            Some("robotics.kinematics.functionality_regression")
        );
        assert_eq!(hala_robotics_kinematics_diagnostic_tag(1u32 << 11), None);
        assert!(hala_robotics_kinematics_foundation_freeze_ready());
        assert!(hala_robotics_kinematics_foundation_json().contains("\"stage_manifest\""));
        assert!(hala_robotics_kinematics_foundation_json().contains("\"workspace_entry_id\""));
        assert!(hala_robotics_kinematics_workspace_entry_json().contains("\"stage_manifest\""));
        assert!(hala_robotics_kinematics_workspace_entry_json().contains("\"route_contracts\""));
        assert!(hala_robotics_kinematics_foundation_json().contains("\"public_sample_contracts\""));
        assert!(assets.contains_key("foundation_packet"));
        assert!(assets.contains_key("hardware_promotion"));
        assert!(assets.contains_key("external_bridge_exit"));
    }

    #[test]
    fn test_robotics_kinematics_registry_accessors_match_frozen_order() {
        let runtime_alignment = hala_robotics_kinematics_runtime_alignment();
        let integration_targets = hala_robotics_kinematics_integration_targets();
        let reference_profiles = hala_robotics_kinematics_reference_profiles();
        let asset_paths = hala_robotics_kinematics_asset_paths();
        let asset_documents = hala_robotics_kinematics_asset_documents();
        let formal_objects = hala_robotics_kinematics_formal_objects();
        let formal_asset_packs = hala_robotics_kinematics_formal_asset_packs();
        let workflow_contracts = hala_robotics_kinematics_workflow_contracts();
        let acceptance_gates = hala_robotics_kinematics_acceptance_gates();
        let acceptance_cases = hala_robotics_kinematics_acceptance_cases();
        let template_assets = hala_robotics_kinematics_template_assets();
        let stage_deliverables = hala_robotics_kinematics_stage_deliverables();
        let hardware_lanes = hala_robotics_kinematics_hardware_evaluation_lanes();
        let route_contracts = hala_robotics_kinematics_workspace_entry_routes();
        let workspace_handoffs = hala_robotics_kinematics_workspace_handoffs();
        let public_sample_contracts = hala_robotics_kinematics_public_sample_contracts();
        let public_sample_packages = hala_robotics_kinematics_public_sample_packages();
        let public_sample_inventory = hala_robotics_kinematics_public_sample_inventory();
        let backflow_targets = hala_robotics_kinematics_foundation_backflow_targets();
        let dynamics_template_path =
            "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json";

        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_count(),
            runtime_alignment.len()
        );
        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_at(1),
            Some(runtime_alignment[1])
        );
        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_at(runtime_alignment.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_find("array.tensor_sparse_container"),
            Some("array.tensor_sparse_container")
        );
        assert_eq!(
            hala_robotics_kinematics_runtime_alignment_find("missing.runtime_alignment"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_integration_target_count(),
            integration_targets.len()
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target_at(2),
            Some(integration_targets[2])
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target("task_scheduler"),
            Some("task_scheduler")
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target_find("task_scheduler"),
            Some("task_scheduler")
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target("missing_target"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_integration_target_find("missing_target"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_reference_profile_count(),
            reference_profiles.len()
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile_at(0),
            Some(reference_profiles[0])
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile("isaac_sim_result_interpretation_threshold"),
            Some("isaac_sim_result_interpretation_threshold")
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile_find(
                "isaac_sim_result_interpretation_threshold"
            ),
            Some("isaac_sim_result_interpretation_threshold")
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile("missing_profile"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_reference_profile_find("missing_profile"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_asset_path_count(),
            asset_paths.len()
        );
        assert_eq!(
            hala_robotics_kinematics_asset_path_at(7),
            Some(asset_paths[7])
        );
        assert_eq!(
            hala_robotics_kinematics_asset_path(dynamics_template_path),
            Some(dynamics_template_path)
        );
        assert_eq!(
            hala_robotics_kinematics_asset_path_find(dynamics_template_path),
            Some(dynamics_template_path)
        );
        assert_eq!(
            hala_robotics_kinematics_asset_path("missing/asset.json"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_asset_path_find("missing/asset.json"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_asset_document_count(),
            asset_documents.len()
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document_at(3),
            Some(&asset_documents[3])
        );
        assert_eq!(
            hala_robotics_kinematics_asset_document_at(asset_documents.len()),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_formal_object_count(),
            formal_objects.len()
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object_at(2),
            Some(&formal_objects[2])
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object_at(formal_objects.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object("pose_record"),
            formal_objects
                .iter()
                .find(|item| item.object_id == "pose_record")
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object_find("pose_record"),
            formal_objects
                .iter()
                .find(|item| item.object_id == "pose_record")
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object("missing_object"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_formal_object_find("missing_object"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack_count(),
            formal_asset_packs.len()
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack_at(1),
            Some(&formal_asset_packs[1])
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack_at(formal_asset_packs.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack("planning_and_perception_cache_package"),
            formal_asset_packs
                .iter()
                .find(|item| item.pack_id == "planning_and_perception_cache_package")
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack_find(
                "planning_and_perception_cache_package"
            ),
            formal_asset_packs
                .iter()
                .find(|item| item.pack_id == "planning_and_perception_cache_package")
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack("missing_pack"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_formal_asset_pack_find("missing_pack"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_workflow_contract_count(),
            workflow_contracts.len()
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract_at(0),
            Some(&workflow_contracts[0])
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract_at(workflow_contracts.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract(
                "planning_strategy_and_control_configuration"
            ),
            workflow_contracts
                .iter()
                .find(|item| item.workflow_id == "planning_strategy_and_control_configuration")
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract_find(
                "planning_strategy_and_control_configuration"
            ),
            workflow_contracts
                .iter()
                .find(|item| item.workflow_id == "planning_strategy_and_control_configuration")
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract("missing_workflow"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_workflow_contract_find("missing_workflow"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_acceptance_gate_count(),
            acceptance_gates.len()
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate_at(4),
            Some(&acceptance_gates[4])
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate_at(acceptance_gates.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate("runtime_budget"),
            acceptance_gates
                .iter()
                .find(|item| item.gate_id == "runtime_budget")
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate_find("runtime_budget"),
            acceptance_gates
                .iter()
                .find(|item| item.gate_id == "runtime_budget")
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate("missing_gate"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_gate_find("missing_gate"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_acceptance_case_count(),
            acceptance_cases.len()
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case_at(1),
            Some(&acceptance_cases[1])
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case_at(acceptance_cases.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case("robotics_kinematics_dynamics_case_v1"),
            acceptance_cases
                .iter()
                .find(|item| item.case_id == "robotics_kinematics_dynamics_case_v1")
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case_find("robotics_kinematics_dynamics_case_v1"),
            acceptance_cases
                .iter()
                .find(|item| item.case_id == "robotics_kinematics_dynamics_case_v1")
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case("missing_case"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_acceptance_case_find("missing_case"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_template_asset_count(),
            template_assets.len()
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset_at(2),
            Some(&template_assets[2])
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset_at(template_assets.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset("robotics_kinematics_dynamics_replay"),
            template_assets
                .iter()
                .find(|item| item.template_id == "robotics_kinematics_dynamics_replay")
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset_find("robotics_kinematics_dynamics_replay"),
            template_assets
                .iter()
                .find(|item| item.template_id == "robotics_kinematics_dynamics_replay")
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset("missing_template"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_template_asset_find("missing_template"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_stage_deliverable_count(),
            stage_deliverables.len()
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable_at(0),
            Some(&stage_deliverables[0])
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable_at(stage_deliverables.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable("foundation_workspace_entry"),
            stage_deliverables
                .iter()
                .find(|item| item.deliverable_id == "foundation_workspace_entry")
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable_find("foundation_workspace_entry"),
            stage_deliverables
                .iter()
                .find(|item| item.deliverable_id == "foundation_workspace_entry")
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable("missing_deliverable"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_stage_deliverable_find("missing_deliverable"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_external_bridge("ros2_workflow_reference_bridge"),
            hala_robotics_kinematics_external_bridges()
                .iter()
                .find(|item| item.bridge_id == "ros2_workflow_reference_bridge")
        );
        assert_eq!(
            hala_robotics_kinematics_external_bridge_find("ros2_workflow_reference_bridge"),
            hala_robotics_kinematics_external_bridges()
                .iter()
                .find(|item| item.bridge_id == "ros2_workflow_reference_bridge")
        );
        assert_eq!(
            hala_robotics_kinematics_external_bridge("missing_bridge"),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_external_bridge_find("missing_bridge"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_hardware_evaluation_lane_count(),
            hardware_lanes.len()
        );
        assert_eq!(
            hala_robotics_kinematics_hardware_evaluation_lane_at(3),
            Some(hardware_lanes[3])
        );
        assert_eq!(
            hala_robotics_kinematics_hardware_evaluation_lane("avx512_collision_batch"),
            Some("avx512_collision_batch")
        );
        assert_eq!(
            hala_robotics_kinematics_hardware_evaluation_lane("missing_lane"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_workspace_entry_route_count(),
            route_contracts.len()
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_entry_route_at(1),
            Some(&route_contracts[1])
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_entry_route_at(route_contracts.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff_count(),
            workspace_handoffs.len()
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff_at(1),
            Some(&workspace_handoffs[1])
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff_at(workspace_handoffs.len()),
            None
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff(
                "robotics.kinematics.task_scheduler_handoff"
            ),
            Some(&workspace_handoffs[1])
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff_find(
                "robotics.kinematics.task_scheduler_handoff"
            ),
            Some(&workspace_handoffs[1])
        );
        assert_eq!(
            hala_robotics_kinematics_workspace_handoff_for_target("project_engineering_space"),
            Some(&workspace_handoffs[2])
        );
        assert!(workspace_handoffs
            .iter()
            .all(|handoff| hala_robotics_kinematics_workspace_handoff_ready(handoff)));
        assert_eq!(
            workspace_handoffs[0].public_sample_ids,
            &[
                "robotics_kinematics_teaching_case_v1",
                "robotics_kinematics_dynamics_case_v1",
                "robotics_kinematics_sensor_case_v1",
            ]
        );
        assert_eq!(
            workspace_handoffs[0].diagnostic_tags,
            &[
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
                "robotics.kinematics.workspace_entry_ready",
            ]
        );

        assert_eq!(
            hala_robotics_kinematics_public_sample_contract_count(),
            public_sample_contracts.len()
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_contract_at(2),
            Some(&public_sample_contracts[2])
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_contract_at(public_sample_contracts.len()),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_public_sample_package_count(),
            public_sample_packages.len()
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_package_at(1),
            Some(&public_sample_packages[1])
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_package("robotics_kinematics_sensor_case_v1"),
            Some(&public_sample_packages[2])
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_package("missing_sample"),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_public_sample_inventory_count(),
            public_sample_inventory.len()
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_inventory_at(0),
            Some(&public_sample_inventory[0])
        );
        assert_eq!(
            hala_robotics_kinematics_public_sample_inventory_at(public_sample_inventory.len()),
            None
        );

        assert_eq!(
            hala_robotics_kinematics_foundation_backflow_target_count(),
            backflow_targets.len()
        );
        assert_eq!(
            hala_robotics_kinematics_foundation_backflow_target_at(2),
            Some(backflow_targets[2])
        );
        assert_eq!(
            hala_robotics_kinematics_foundation_backflow_target("doc02.memory.object_pool"),
            Some("doc02.memory.object_pool")
        );
        assert_eq!(
            hala_robotics_kinematics_foundation_backflow_target("missing_target"),
            None
        );
    }

    #[test]
    fn test_robotics_kinematics_sample_bundle_exports() {
        let teaching_case =
            hala_robotics_kinematics_acceptance_case("robotics_kinematics_teaching_case_v1")
                .unwrap();
        let dynamics_case =
            hala_robotics_kinematics_acceptance_case("robotics_kinematics_dynamics_case_v1")
                .unwrap();
        let sensor_case =
            hala_robotics_kinematics_acceptance_case("robotics_kinematics_sensor_case_v1").unwrap();
        let teaching_contract =
            hala_robotics_kinematics_public_sample_contract("robotics_kinematics_teaching_case_v1")
                .unwrap();
        let dynamics_contract =
            hala_robotics_kinematics_public_sample_contract("robotics_kinematics_dynamics_case_v1")
                .unwrap();
        let sensor_contract =
            hala_robotics_kinematics_public_sample_contract("robotics_kinematics_sensor_case_v1")
                .unwrap();
        let teaching_bundle = hala_robotics_kinematics_sample_teaching();
        let planning_bundle = hala_robotics_kinematics_sample_planning_control();
        let dynamics_bundle = hala_robotics_kinematics_sample_dynamics();
        let sensor_bundle = hala_robotics_kinematics_sample_sensor_loading();

        assert_eq!(hala_robotics_kinematics_sample_bundles().len(), 3);
        assert_eq!(
            teaching_case.builder,
            "hala_robotics_kinematics_sample_teaching"
        );
        assert_eq!(
            dynamics_case.builder,
            "hala_robotics_kinematics_sample_dynamics"
        );
        assert_eq!(
            sensor_case.builder,
            "hala_robotics_kinematics_sample_sensor_loading"
        );

        assert_eq!(teaching_bundle.sample_id, teaching_case.case_id);
        assert_eq!(teaching_bundle.asset_path, teaching_contract.asset_path);
        assert_eq!(planning_bundle.sample_id, dynamics_bundle.sample_id);
        assert_eq!(
            teaching_bundle.result_package_path,
            teaching_contract.result_package_path
        );

        assert_eq!(dynamics_bundle.sample_id, dynamics_case.case_id);
        assert_eq!(dynamics_bundle.template_id, dynamics_case.template_id);
        assert_eq!(dynamics_bundle.asset_path, dynamics_contract.asset_path);
        assert_eq!(
            dynamics_bundle.cache_package_path,
            dynamics_contract.cache_package_path
        );

        assert_eq!(sensor_bundle.sample_id, sensor_case.case_id);
        assert_eq!(sensor_bundle.template_id, sensor_contract.template_id);
        assert_eq!(
            sensor_bundle.scenario_package_path,
            sensor_contract.scenario_package_path
        );
        assert_eq!(
            hala_robotics_kinematics_sample_bundle("robotics_kinematics_sensor_case_v1").unwrap(),
            sensor_bundle
        );
        assert!(hala_robotics_kinematics_sample_bundle("missing_case").is_none());
    }

    #[test]
    fn test_robotics_kinematics_sensor_sample_bundle_matches_frozen_asset_values() {
        let sensor_bundle = hala_robotics_kinematics_sample_sensor_loading();

        assert_eq!(sensor_bundle.sample_name, "sensor_mount_rp");
        assert_eq!(
            sensor_bundle.reference_profile,
            "isaac_sim_result_interpretation_threshold"
        );
        assert_eq!(sensor_bundle.base_frame, "world");
        assert_eq!(sensor_bundle.tool_frame, "camera_optical");
        assert_eq!(sensor_bundle.joint_values, &[PI / 2.0, 0.15]);
        assert_eq!(sensor_bundle.expected_position, [0.0, 0.7, 0.45]);
        assert_eq!(
            sensor_bundle.expected_quaternion,
            [0.7071067811865476, 0.0, 0.0, 0.7071067811865476]
        );
        assert_eq!(
            sensor_bundle.condition_metric_id,
            HALA_ROBOTICS_KINEMATICS_CONDITION_METRIC_ID
        );
        assert_eq!(sensor_bundle.runtime_budget_us, 2000.0);
    }
}
