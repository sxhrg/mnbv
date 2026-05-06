import json
from dataclasses import replace
import pytest

from hala.robotics import (
    RoboticsKinematicsAlignmentEntry,
    RoboticsKinematicsAssetPathEntry,
    RoboticsKinematicsBackflowTargetEntry,
    RoboticsKinematicsCapabilityContract,
    RoboticsKinematicsCommitmentLevel,
    RoboticsKinematicsExternalBridgePolicy,
    RoboticsKinematicsFrozenObjectIdEntry,
    RoboticsKinematicsHardwareEvaluationLaneEntry,
    RoboticsKinematicsIntegrationTargetEntry,
    RoboticsKinematicsInternalValidationCapabilityIdEntry,
    RoboticsKinematicsPackageKind,
    RoboticsKinematicsPublicSampleManifest,
    RoboticsKinematicsPublicCapabilityIdEntry,
    RoboticsKinematicsReferenceProfileEntry,
    RoboticsKinematicsResultInterpretation,
    RoboticsKinematicsRuntimeAlignmentEntry,
    RoboticsKinematicsStage,
    RoboticsKinematicsWorkflowEntryRequest,
    RoboticsKinematicsWorkspaceHandoffBundle,
    hala_robotics_kinematics_acceptance_gate_at,
    hala_robotics_kinematics_acceptance_gate_count,
    hala_robotics_kinematics_acceptance_gate_default,
    hala_robotics_kinematics_acceptance_gate_find,
    hala_robotics_kinematics_acceptance_gates,
    hala_robotics_kinematics_acceptance_run,
    hala_robotics_kinematics_asset_document,
    hala_robotics_kinematics_asset_document_at,
    hala_robotics_kinematics_asset_document_count,
    hala_robotics_kinematics_asset_document_find,
    hala_robotics_kinematics_asset_document_read,
    hala_robotics_kinematics_asset_documents,
    hala_robotics_kinematics_asset_path,
    hala_robotics_kinematics_asset_path_at,
    hala_robotics_kinematics_asset_path_count,
    hala_robotics_kinematics_asset_path_entries,
    hala_robotics_kinematics_asset_path_find,
    hala_robotics_kinematics_asset_paths,
    hala_robotics_kinematics_bridge_exit_plan,
    hala_robotics_kinematics_capability_contract,
    hala_robotics_kinematics_capability_contract_at,
    hala_robotics_kinematics_capability_contract_count,
    hala_robotics_kinematics_capability_contract_find,
    hala_robotics_kinematics_capability_contracts,
    hala_robotics_kinematics_capture_pose,
    hala_robotics_kinematics_default_public_sample_contract_for_workflow,
    hala_robotics_kinematics_default_public_sample_id_for_workflow,
    hala_robotics_kinematics_default_public_sample_manifest_for_workflow,
    hala_robotics_kinematics_default_public_sample_package_for_workflow,
    hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow,
    hala_robotics_kinematics_explain_report_validate,
    hala_robotics_kinematics_external_bridge_at,
    hala_robotics_kinematics_external_bridge_count,
    hala_robotics_kinematics_external_bridge_find,
    hala_robotics_kinematics_external_bridges,
    hala_robotics_kinematics_external_bridge_policy,
    hala_robotics_kinematics_foundation_json,
    hala_robotics_kinematics_foundation_packet,
    hala_robotics_kinematics_foundation_backflow_target_at,
    hala_robotics_kinematics_foundation_backflow_target_count,
    hala_robotics_kinematics_foundation_backflow_target_entries,
    hala_robotics_kinematics_foundation_backflow_target_find,
    hala_robotics_kinematics_foundation_backflow_targets,
    hala_robotics_kinematics_foundation_manifest,
    hala_robotics_kinematics_foundation_manifest_json,
    hala_robotics_kinematics_foundation_workspace_entry,
    hala_robotics_kinematics_formal_asset_pack_at,
    hala_robotics_kinematics_formal_asset_pack_count,
    hala_robotics_kinematics_formal_asset_pack_find,
    hala_robotics_kinematics_formal_asset_packs,
    hala_robotics_kinematics_formal_object_at,
    hala_robotics_kinematics_formal_object_count,
    hala_robotics_kinematics_formal_object_find,
    hala_robotics_kinematics_formal_objects,
    hala_robotics_kinematics_frozen_object_id_entries,
    hala_robotics_kinematics_frozen_object_ids,
    hala_robotics_kinematics_hardware_evaluation_lane_at,
    hala_robotics_kinematics_hardware_evaluation_lane_count,
    hala_robotics_kinematics_hardware_evaluation_lane_entries,
    hala_robotics_kinematics_hardware_evaluation_lane_find,
    hala_robotics_kinematics_hardware_evaluation_lanes,
    hala_robotics_kinematics_hardware_promotion_lane_find,
    hala_robotics_kinematics_hardware_promotion_lanes,
    hala_robotics_kinematics_hardware_promotion_profile,
    hala_robotics_kinematics_integration_target,
    hala_robotics_kinematics_integration_target_at,
    hala_robotics_kinematics_integration_target_count,
    hala_robotics_kinematics_integration_target_entries,
    hala_robotics_kinematics_integration_target_find,
    hala_robotics_kinematics_integration_targets,
    hala_robotics_kinematics_performance_baseline,
    hala_robotics_kinematics_joint_parameter_table_validate,
    hala_robotics_kinematics_internal_validation_capability_id_entries,
    hala_robotics_kinematics_internal_validation_capability_ids,
    hala_robotics_kinematics_object_validate,
    hala_robotics_kinematics_pose_record_validate,
    hala_robotics_kinematics_shared_foundation_alignment,
    hala_robotics_kinematics_shared_foundation_alignment_entries,
    hala_robotics_kinematics_promotion_rules,
    hala_robotics_kinematics_public_capability_id_entries,
    hala_robotics_kinematics_public_capability_ids,
    hala_robotics_kinematics_public_sample_contract_at,
    hala_robotics_kinematics_public_sample_contract_count,
    hala_robotics_kinematics_public_sample_contract_find,
    hala_robotics_kinematics_public_sample_contracts,
    hala_robotics_kinematics_public_sample_inventory,
    hala_robotics_kinematics_public_sample_inventory_at,
    hala_robotics_kinematics_public_sample_inventory_count,
    hala_robotics_kinematics_public_sample_inventory_entry,
    hala_robotics_kinematics_public_sample_inventory_find,
    hala_robotics_kinematics_public_sample_manifest,
    hala_robotics_kinematics_public_sample_manifest_at,
    hala_robotics_kinematics_public_sample_manifest_count,
    hala_robotics_kinematics_public_sample_manifest_find,
    hala_robotics_kinematics_public_sample_manifest_json,
    hala_robotics_kinematics_public_sample_manifests,
    hala_robotics_kinematics_public_sample_package_at,
    hala_robotics_kinematics_public_sample_package_build,
    hala_robotics_kinematics_public_sample_package_count,
    hala_robotics_kinematics_public_sample_package_find,
    hala_robotics_kinematics_public_sample_packages,
    hala_robotics_kinematics_result_cache_scenario_package_at,
    hala_robotics_kinematics_result_cache_scenario_package_count,
    hala_robotics_kinematics_result_cache_scenario_package_find,
    hala_robotics_kinematics_result_cache_scenario_package_ready,
    hala_robotics_kinematics_result_cache_scenario_packages,
    hala_robotics_kinematics_reference_alignment,
    hala_robotics_kinematics_reference_alignment_entries,
    hala_robotics_kinematics_result_interpretation,
    hala_robotics_kinematics_reference_profile,
    hala_robotics_kinematics_reference_profile_at,
    hala_robotics_kinematics_reference_profile_count,
    hala_robotics_kinematics_reference_profile_entries,
    hala_robotics_kinematics_reference_profile_find,
    hala_robotics_kinematics_reference_profiles,
    hala_robotics_kinematics_report_build,
    hala_robotics_kinematics_run_acceptance_case_by_index,
    hala_robotics_kinematics_sample_by_index,
    hala_robotics_kinematics_sample_bundle,
    hala_robotics_kinematics_sample_planning_control,
    hala_robotics_kinematics_sample_dynamics,
    hala_robotics_kinematics_sample_teaching,
    hala_robotics_kinematics_runtime_alignment,
    hala_robotics_kinematics_runtime_alignment_at,
    hala_robotics_kinematics_runtime_alignment_count,
    hala_robotics_kinematics_runtime_alignment_entries,
    hala_robotics_kinematics_runtime_alignment_find,
    hala_robotics_kinematics_shared_foundation_reuse_points,
    hala_robotics_kinematics_workflow_contract_at,
    hala_robotics_kinematics_workflow_contract_count,
    hala_robotics_kinematics_workflow_contract_find,
    hala_robotics_kinematics_workflow_contracts,
    hala_robotics_kinematics_workspace_entry_json,
    hala_robotics_kinematics_workspace_handoff_at,
    hala_robotics_kinematics_workspace_handoff_bundle_build,
    hala_robotics_kinematics_workspace_handoff_bundle_from_manifest,
    hala_robotics_kinematics_workspace_handoff_bundle_from_manifest_json,
    hala_robotics_kinematics_workspace_handoff_bundle_ready,
    hala_robotics_kinematics_workflow_entry_request_build,
    hala_robotics_kinematics_workflow_entry_request_json,
    hala_robotics_kinematics_workspace_handoff_count,
    hala_robotics_kinematics_workspace_handoff_find,
    hala_robotics_kinematics_workspace_handoff_for_target,
    hala_robotics_kinematics_workspace_handoff_ready,
    hala_robotics_kinematics_workspace_handoffs,
    hala_robotics_kinematics_workspace_entry_route,
    hala_robotics_kinematics_workspace_entry_route_at,
    hala_robotics_kinematics_workspace_entry_route_count,
    hala_robotics_kinematics_workspace_entry_route_find,
    hala_robotics_kinematics_workspace_entry_routes,
)


def test_foundation_freeze_registry_index_accessors_cover_formal_and_gate_surfaces() -> None:
    formal_objects = hala_robotics_kinematics_formal_objects()
    formal_asset_packs = hala_robotics_kinematics_formal_asset_packs()
    workflow_contracts = hala_robotics_kinematics_workflow_contracts()
    acceptance_gates = hala_robotics_kinematics_acceptance_gates()

    assert hala_robotics_kinematics_formal_object_count() == len(formal_objects) == 4
    assert hala_robotics_kinematics_formal_object_at(0) == formal_objects[0]
    assert formal_objects[0].object_id == "kinematics_object"
    assert hala_robotics_kinematics_formal_object_at(-1) is None
    assert hala_robotics_kinematics_formal_object_at(99) is None
    assert hala_robotics_kinematics_formal_object_find("pose_record") == formal_objects[2]

    assert hala_robotics_kinematics_formal_asset_pack_count() == len(formal_asset_packs) == 3
    assert hala_robotics_kinematics_formal_asset_pack_at(1) == formal_asset_packs[1]
    assert formal_asset_packs[1].pack_id == "planning_and_perception_cache_package"
    assert hala_robotics_kinematics_formal_asset_pack_at(-1) is None
    assert hala_robotics_kinematics_formal_asset_pack_at(99) is None
    assert (
        hala_robotics_kinematics_formal_asset_pack_find("planning_and_perception_cache_package")
        == formal_asset_packs[1]
    )

    assert hala_robotics_kinematics_workflow_contract_count() == len(workflow_contracts) == 3
    assert hala_robotics_kinematics_workflow_contract_at(2) == workflow_contracts[2]
    assert workflow_contracts[2].workflow_id == "planning_strategy_and_control_configuration"
    assert hala_robotics_kinematics_workflow_contract_at(-1) is None
    assert hala_robotics_kinematics_workflow_contract_at(99) is None
    assert (
        hala_robotics_kinematics_workflow_contract_find("planning_strategy_and_control_configuration")
        == workflow_contracts[2]
    )

    assert hala_robotics_kinematics_acceptance_gate_count() == len(acceptance_gates) == 5
    assert hala_robotics_kinematics_acceptance_gate_at(0) == acceptance_gates[0]
    assert acceptance_gates[0].gate_id == "formal_object_coverage"
    assert hala_robotics_kinematics_acceptance_gate_at(-1) is None
    assert hala_robotics_kinematics_acceptance_gate_at(99) is None
    runtime_budget_gate = hala_robotics_kinematics_acceptance_gate_find("runtime_budget")
    assert runtime_budget_gate is not None
    assert runtime_budget_gate.gate_id == "runtime_budget"
    assert runtime_budget_gate in acceptance_gates


def test_external_bridge_registry_index_accessors_match_foundation_packet() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    external_bridges = hala_robotics_kinematics_external_bridges()

    assert external_bridges
    assert hala_robotics_kinematics_external_bridge_count() == len(external_bridges)
    assert hala_robotics_kinematics_external_bridge_count() == len(packet.external_bridges)
    assert hala_robotics_kinematics_external_bridge_at(0) == external_bridges[0]
    assert hala_robotics_kinematics_external_bridge_at(-1) is None
    assert hala_robotics_kinematics_external_bridge_at(len(external_bridges)) is None
    assert hala_robotics_kinematics_external_bridge_find(external_bridges[0].bridge_id) == external_bridges[0]
    assert packet.external_bridges == external_bridges


def test_shared_foundation_alignment_entries_match_frozen_mapping_and_exports() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    mapping = hala_robotics_kinematics_shared_foundation_alignment()
    entries = hala_robotics_kinematics_shared_foundation_alignment_entries()

    assert entries == (
        RoboticsKinematicsAlignmentEntry(
            key="error_model",
            value="runtime.error_model",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="diagnostic_tags",
            value="runtime.diagnostic_tags",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="memory_pool",
            value="memory.object_pool",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="tensor_sparse_container",
            value="array.tensor_sparse_container",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="numeric_core",
            value="numeric.special_function_core",
        ),
    )
    assert tuple(entry.key for entry in entries) == tuple(mapping.keys())
    assert {entry.key: entry.value for entry in entries} == mapping
    assert packet.shared_foundation_alignment == mapping


def test_reference_alignment_entries_match_frozen_mapping_and_exports() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    mapping = hala_robotics_kinematics_reference_alignment()
    entries = hala_robotics_kinematics_reference_alignment_entries()

    assert entries == (
        RoboticsKinematicsAlignmentEntry(
            key="workflow_reference",
            value="ROS 2 workflow",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="capability_threshold",
            value="MATLAB Robotics System Toolbox",
        ),
        RoboticsKinematicsAlignmentEntry(
            key="result_interpretation",
            value="Isaac Sim",
        ),
    )
    assert tuple(entry.key for entry in entries) == tuple(mapping.keys())
    assert {entry.key: entry.value for entry in entries} == mapping
    assert packet.reference_alignment == mapping


def test_external_bridge_policy_matches_typed_freeze_surface_and_mapping_behavior() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    policy = hala_robotics_kinematics_external_bridge_policy()

    assert policy == RoboticsKinematicsExternalBridgePolicy(
        ros2_scope="workflow_reference_only",
        matlab_scope="capability_threshold_only",
        isaac_sim_scope="result_interpretation_only",
        replacement_plan=(
            "keep all public workflows, object packages, cache packages, and workspace routes "
            "on self-owned implementations"
        ),
        exit_condition=(
            "desktop workspace, task scheduler, and project engineering space all ingest "
            "hala-owned packages without external bridge metadata"
        ),
    )
    assert tuple(policy) == (
        "ros2_scope",
        "matlab_scope",
        "isaac_sim_scope",
        "replacement_plan",
        "exit_condition",
    )
    assert dict(policy) == policy.to_dict()
    assert policy["ros2_scope"] == policy.ros2_scope
    assert packet.external_bridge_policy == policy


def test_result_interpretation_contract_matches_frozen_asset_packet_and_workspace_entry() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    contract = hala_robotics_kinematics_result_interpretation()
    foundation_asset = json.loads(hala_robotics_kinematics_foundation_json())
    workspace_asset = json.loads(hala_robotics_kinematics_workspace_entry_json())
    expected_payload = {
        "condition_metric_id": "reciprocal_nonzero_jacobian_condition",
        "condition_estimate_formula": (
            "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian"
        ),
        "condition_estimate_range": [0.0, 1.0],
        "condition_low_warning_threshold": 0.12,
        "condition_estimate_note": (
            "joint-limit margin remains a separate frozen metric and is not folded into "
            "condition_estimate"
        ),
    }

    assert contract == RoboticsKinematicsResultInterpretation(
        condition_metric_id="reciprocal_nonzero_jacobian_condition",
        condition_estimate_formula=(
            "smallest_nonzero_singular_value_over_largest_singular_value_of_geometric_jacobian"
        ),
        condition_estimate_range=(0.0, 1.0),
        condition_low_warning_threshold=0.12,
        condition_estimate_note=(
            "joint-limit margin remains a separate frozen metric and is not folded into "
            "condition_estimate"
        ),
    )
    assert packet.result_interpretation == contract
    assert workspace_entry.result_interpretation == contract
    assert foundation_asset["result_interpretation"] == expected_payload
    assert workspace_asset["result_interpretation"] == expected_payload
    assert workspace_entry.asset_inventory["result_interpretation"] == expected_payload


def test_runtime_alignment_helpers_match_frozen_contract_list() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    runtime_alignment = hala_robotics_kinematics_runtime_alignment()
    entries = hala_robotics_kinematics_runtime_alignment_entries()
    workspace_asset = json.loads(hala_robotics_kinematics_workspace_entry_json())

    assert runtime_alignment == (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
    )
    assert entries == (
        RoboticsKinematicsRuntimeAlignmentEntry(value="runtime.error_model"),
        RoboticsKinematicsRuntimeAlignmentEntry(value="runtime.diagnostic_tags"),
        RoboticsKinematicsRuntimeAlignmentEntry(value="memory.object_pool"),
        RoboticsKinematicsRuntimeAlignmentEntry(value="array.tensor_sparse_container"),
        RoboticsKinematicsRuntimeAlignmentEntry(value="numeric.special_function_core"),
    )
    assert tuple(entry.value for entry in entries) == runtime_alignment
    assert hala_robotics_kinematics_runtime_alignment_count() == len(runtime_alignment)
    assert hala_robotics_kinematics_runtime_alignment_at(0) == runtime_alignment[0]
    assert hala_robotics_kinematics_runtime_alignment_at(4) == runtime_alignment[4]
    assert hala_robotics_kinematics_runtime_alignment_at(-1) is None
    assert hala_robotics_kinematics_runtime_alignment_at(len(runtime_alignment)) is None
    assert (
        hala_robotics_kinematics_runtime_alignment_find("array.tensor_sparse_container")
        == runtime_alignment[3]
    )
    assert hala_robotics_kinematics_runtime_alignment_find("missing.runtime_alignment") is None
    assert packet.runtime_alignment == runtime_alignment
    assert workspace_entry.runtime_alignment == runtime_alignment
    assert workspace_asset["runtime_alignment"] == list(runtime_alignment)
    assert workspace_entry.asset_inventory["runtime_alignment"] == runtime_alignment


def test_foundation_id_entries_match_frozen_packet_lists() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    frozen_object_ids = hala_robotics_kinematics_frozen_object_ids()
    frozen_object_entries = hala_robotics_kinematics_frozen_object_id_entries()
    public_capability_ids = hala_robotics_kinematics_public_capability_ids()
    public_capability_entries = hala_robotics_kinematics_public_capability_id_entries()
    internal_validation_capability_ids = (
        hala_robotics_kinematics_internal_validation_capability_ids()
    )
    internal_validation_capability_entries = (
        hala_robotics_kinematics_internal_validation_capability_id_entries()
    )

    assert frozen_object_entries == tuple(
        RoboticsKinematicsFrozenObjectIdEntry(value=object_id)
        for object_id in frozen_object_ids
    )
    assert tuple(entry.value for entry in frozen_object_entries) == frozen_object_ids
    assert packet.frozen_objects == frozen_object_ids

    assert public_capability_entries == tuple(
        RoboticsKinematicsPublicCapabilityIdEntry(value=capability_id)
        for capability_id in public_capability_ids
    )
    assert tuple(entry.value for entry in public_capability_entries) == public_capability_ids
    assert packet.public_capabilities == public_capability_ids
    assert public_capability_ids[-3:] == (
        "kinematics_workspace_entry_routes",
        "kinematics_workspace_handoffs",
        "kinematics_result_cache_scenario_packages",
    )

    assert internal_validation_capability_entries == tuple(
        RoboticsKinematicsInternalValidationCapabilityIdEntry(value=capability_id)
        for capability_id in internal_validation_capability_ids
    )
    assert (
        tuple(entry.value for entry in internal_validation_capability_entries)
        == internal_validation_capability_ids
    )
    assert packet.internal_validation_capabilities == internal_validation_capability_ids


def test_foundation_metadata_query_helpers_match_packet_and_registry_order() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    asset_documents = hala_robotics_kinematics_asset_documents()
    asset_paths = hala_robotics_kinematics_asset_paths()
    asset_path_entries = hala_robotics_kinematics_asset_path_entries()
    integration_targets = hala_robotics_kinematics_integration_targets()
    integration_target_entries = hala_robotics_kinematics_integration_target_entries()
    reference_profiles = hala_robotics_kinematics_reference_profiles()
    reference_profile_entries = hala_robotics_kinematics_reference_profile_entries()

    assert integration_targets == (
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    )
    assert packet.integration_targets == integration_targets
    assert hala_robotics_kinematics_integration_target_count() == len(integration_targets)
    assert hala_robotics_kinematics_integration_target_at(0) == integration_targets[0]
    assert hala_robotics_kinematics_integration_target_at(2) == integration_targets[2]
    assert hala_robotics_kinematics_integration_target_at(-1) is None
    assert hala_robotics_kinematics_integration_target_at(len(integration_targets)) is None
    assert integration_target_entries == tuple(
        RoboticsKinematicsIntegrationTargetEntry(value=target)
        for target in integration_targets
    )
    assert tuple(entry.value for entry in integration_target_entries) == integration_targets
    assert hala_robotics_kinematics_integration_target("task_scheduler") == integration_targets[1]
    assert (
        hala_robotics_kinematics_integration_target_find("task_scheduler")
        == integration_targets[1]
    )
    assert hala_robotics_kinematics_integration_target("missing_target") is None
    assert hala_robotics_kinematics_integration_target_find("missing_target") is None

    assert reference_profiles == (
        "ros2_workflow_reference",
        "matlab_robotics_system_toolbox_capability_threshold",
        "isaac_sim_result_interpretation_threshold",
    )
    assert packet.reference_profiles == reference_profiles
    assert hala_robotics_kinematics_reference_profile_count() == len(reference_profiles)
    assert hala_robotics_kinematics_reference_profile_at(0) == reference_profiles[0]
    assert hala_robotics_kinematics_reference_profile_at(2) == reference_profiles[2]
    assert hala_robotics_kinematics_reference_profile_at(-1) is None
    assert hala_robotics_kinematics_reference_profile_at(len(reference_profiles)) is None
    assert reference_profile_entries == tuple(
        RoboticsKinematicsReferenceProfileEntry(value=profile)
        for profile in reference_profiles
    )
    assert tuple(entry.value for entry in reference_profile_entries) == reference_profiles
    assert (
        hala_robotics_kinematics_reference_profile(
            "matlab_robotics_system_toolbox_capability_threshold"
        )
        == reference_profiles[1]
    )
    assert (
        hala_robotics_kinematics_reference_profile_find(
            "matlab_robotics_system_toolbox_capability_threshold"
        )
        == reference_profiles[1]
    )
    assert hala_robotics_kinematics_reference_profile("missing_profile") is None
    assert hala_robotics_kinematics_reference_profile_find("missing_profile") is None

    assert hala_robotics_kinematics_asset_document_count() == len(asset_documents)
    assert hala_robotics_kinematics_asset_document_at(0) == asset_documents[0]
    assert hala_robotics_kinematics_asset_document_at(10) == asset_documents[10]
    assert hala_robotics_kinematics_asset_document_at(-1) is None
    assert hala_robotics_kinematics_asset_document_at(len(asset_documents)) is None

    assert tuple(item.asset_path for item in asset_documents) == asset_paths
    assert asset_path_entries == tuple(
        RoboticsKinematicsAssetPathEntry(value=asset_path) for asset_path in asset_paths
    )
    assert tuple(entry.value for entry in asset_path_entries) == asset_paths
    assert packet.asset_paths == asset_paths
    assert hala_robotics_kinematics_asset_path_count() == len(asset_paths)
    assert hala_robotics_kinematics_asset_path_at(0) == asset_paths[0]
    assert hala_robotics_kinematics_asset_path_at(10) == asset_paths[10]
    assert hala_robotics_kinematics_asset_path_at(-1) is None
    assert hala_robotics_kinematics_asset_path_at(len(asset_paths)) is None
    assert (
        hala_robotics_kinematics_asset_path(
            "rsrc/hala-robotics/bridge-plans/external_reference_exit.json"
        )
        == asset_paths[10]
    )
    assert (
        hala_robotics_kinematics_asset_path_find(
            "rsrc/hala-robotics/bridge-plans/external_reference_exit.json"
        )
        == asset_paths[10]
    )
    assert hala_robotics_kinematics_asset_path("missing/asset.json") is None
    assert hala_robotics_kinematics_asset_path_find("missing/asset.json") is None


def test_foundation_backflow_target_entries_match_frozen_contract_list() -> None:
    packet = hala_robotics_kinematics_foundation_packet()
    backflow_targets = hala_robotics_kinematics_foundation_backflow_targets()
    entries = hala_robotics_kinematics_foundation_backflow_target_entries()
    expected_from_reuse_points = tuple(
        point.writeback_target for point in hala_robotics_kinematics_shared_foundation_reuse_points()
    )

    assert entries == tuple(
        RoboticsKinematicsBackflowTargetEntry(value=value)
        for value in (
            "doc02.runtime.error_model",
            "doc02.memory.object_pool",
            "doc02.array.tensor_sparse_container",
            "doc02.numeric.special_function_core",
        )
    )
    assert tuple(entry.value for entry in entries) == backflow_targets
    assert expected_from_reuse_points == backflow_targets
    assert hala_robotics_kinematics_foundation_backflow_target_count() == len(backflow_targets)
    assert hala_robotics_kinematics_foundation_backflow_target_at(0) == backflow_targets[0]
    assert hala_robotics_kinematics_foundation_backflow_target_at(3) == backflow_targets[3]
    assert hala_robotics_kinematics_foundation_backflow_target_at(-1) is None
    assert (
        hala_robotics_kinematics_foundation_backflow_target_at(len(backflow_targets))
        is None
    )
    assert (
        hala_robotics_kinematics_foundation_backflow_target_find(
            "doc02.array.tensor_sparse_container"
        )
        == backflow_targets[2]
    )
    assert hala_robotics_kinematics_foundation_backflow_target_find("missing.target") is None
    assert packet.foundation_backflow_targets == backflow_targets


def test_capability_contracts_freeze_public_internal_and_promotion_boundaries() -> None:
    contracts = hala_robotics_kinematics_capability_contracts()
    contract_ids = tuple(contract.capability_id for contract in contracts)
    expected_ids = tuple(
        dict.fromkeys(
            (
                *hala_robotics_kinematics_public_capability_ids(),
                *hala_robotics_kinematics_internal_validation_capability_ids(),
                *(rule.capability_id for rule in hala_robotics_kinematics_promotion_rules()),
            )
        )
    )

    assert contract_ids == expected_ids
    assert hala_robotics_kinematics_capability_contract_count() == len(contracts)
    assert hala_robotics_kinematics_capability_contract("formal_kinematics_object") == contracts[0]
    assert hala_robotics_kinematics_capability_contract_at(0) == contracts[0]
    assert hala_robotics_kinematics_capability_contract_at(-1) is None
    assert hala_robotics_kinematics_capability_contract("missing_capability") is None
    assert hala_robotics_kinematics_capability_contract_find("missing_capability") is None

    assert hala_robotics_kinematics_capability_contract_find("formal_kinematics_object") == (
        RoboticsKinematicsCapabilityContract(
            capability_id="formal_kinematics_object",
            commitment_level=RoboticsKinematicsCommitmentLevel.PUBLIC,
            public_contract=True,
            internal_only=False,
            validation_only=False,
            current_stage=RoboticsKinematicsStage.FOUNDATION_FREEZE,
            promotion_target_stage=None,
            promotion_target_commitment=None,
            promotion_condition="",
        )
    )
    assert hala_robotics_kinematics_capability_contract_find("inverse_kinematics") == (
        RoboticsKinematicsCapabilityContract(
            capability_id="inverse_kinematics",
            commitment_level=RoboticsKinematicsCommitmentLevel.INTERNAL,
            public_contract=False,
            internal_only=True,
            validation_only=False,
            current_stage=RoboticsKinematicsStage.FOUNDATION_FREEZE,
            promotion_target_stage=RoboticsKinematicsStage.FIRST_BATCH,
            promotion_target_commitment=RoboticsKinematicsCommitmentLevel.PUBLIC,
            promotion_condition=(
                "promote only after frozen objects, public samples, and report "
                "interpretation stay stable across long-term regression"
            ),
        )
    )
    assert hala_robotics_kinematics_capability_contract_find(
        "kinematics_workspace_handoffs"
    ) == RoboticsKinematicsCapabilityContract(
        capability_id="kinematics_workspace_handoffs",
        commitment_level=RoboticsKinematicsCommitmentLevel.PUBLIC,
        public_contract=True,
        internal_only=False,
        validation_only=False,
        current_stage=RoboticsKinematicsStage.FOUNDATION_FREEZE,
        promotion_target_stage=None,
        promotion_target_commitment=None,
        promotion_condition="",
    )
    assert hala_robotics_kinematics_capability_contract_find(
        "external_bridge_exit_plan"
    ) == RoboticsKinematicsCapabilityContract(
        capability_id="external_bridge_exit_plan",
        commitment_level=RoboticsKinematicsCommitmentLevel.VALIDATION,
        public_contract=False,
        internal_only=False,
        validation_only=True,
        current_stage=RoboticsKinematicsStage.FOUNDATION_FREEZE,
        promotion_target_stage=None,
        promotion_target_commitment=None,
        promotion_condition="",
    )


def test_frozen_object_validators_lock_joint_table_pose_record_and_explain_report() -> None:
    object_handle, acceptance_case = hala_robotics_kinematics_sample_teaching()
    bundle = hala_robotics_kinematics_sample_bundle(acceptance_case.case_id)
    gate = hala_robotics_kinematics_acceptance_gate_default()
    summary = hala_robotics_kinematics_acceptance_run(object_handle, (acceptance_case,), gate)
    pose_record = hala_robotics_kinematics_capture_pose(object_handle, bundle.joint_values)
    report = hala_robotics_kinematics_report_build(
        object_handle,
        gate,
        summary,
        template_id=acceptance_case.template_id,
    )

    assert hala_robotics_kinematics_object_validate(object_handle)
    assert hala_robotics_kinematics_joint_parameter_table_validate(object_handle.joint_parameter_table)
    assert hala_robotics_kinematics_pose_record_validate(pose_record)
    assert hala_robotics_kinematics_explain_report_validate(report)
    assert object_handle.asset_path == "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object"

    assert not hala_robotics_kinematics_object_validate(
        replace(object_handle, asset_path="robotics/task-results/teaching_planar_2r")
    )
    assert not hala_robotics_kinematics_joint_parameter_table_validate(
        replace(object_handle.joint_parameter_table, version_tag="hala.robotics.kinematics.foundation.v0")
    )
    assert not hala_robotics_kinematics_pose_record_validate(
        replace(pose_record, quaternion=(0.0, 0.0, 0.0, 0.0))
    )
    assert not hala_robotics_kinematics_explain_report_validate(
        replace(report, template_id="robotics_kinematics_missing_template")
    )


def test_foundation_manifest_json_locks_workspace_entry_and_public_sample_packages() -> None:
    manifest = hala_robotics_kinematics_foundation_manifest()
    manifest_json = hala_robotics_kinematics_foundation_manifest_json()
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()

    parsed = json.loads(manifest_json)

    assert parsed == manifest
    assert parsed["foundation_ready"] is True
    assert parsed["foundation_readiness"]["promotion_ready"] is True
    assert parsed["workspace_entry"]["entry_id"] == workspace_entry.entry_id
    assert parsed["workspace_entry"]["integration_targets"] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]
    assert (
        parsed["workspace_entry"]["asset_inventory"]["foundation_readiness"]["promotion_ready"] is True
    )
    assert [item["sample_id"] for item in parsed["public_sample_packages"]] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item["sample_id"] for item in parsed["result_cache_scenario_packages"]] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item["sample_id"] for item in parsed["public_sample_inventory"]] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [
        item["sample_id"] for item in parsed["foundation_packet"]["result_cache_scenario_packages"]
    ] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item["sample_id"] for item in parsed["foundation_packet"]["public_sample_inventory"]] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [
        item["sample_id"] for item in parsed["workspace_entry"]["result_cache_scenario_packages"]
    ] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item["sample_id"] for item in parsed["workspace_entry"]["public_sample_inventory"]] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item["target"] for item in parsed["workspace_entry"]["route_contracts"]] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]
    assert [item["target"] for item in parsed["workspace_entry"]["workspace_handoffs"]] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]
    assert [item["target"] for item in parsed["workspace_handoffs"]] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]


def test_asset_document_registry_and_json_loading_lock_resource_inventory() -> None:
    asset_documents = hala_robotics_kinematics_asset_documents()
    asset_paths = hala_robotics_kinematics_asset_paths()
    foundation_packet = json.loads(hala_robotics_kinematics_foundation_json())
    foundation_packet_direct = json.loads(
        hala_robotics_kinematics_asset_document_read("foundation_packet")
    )
    workspace_entry = json.loads(hala_robotics_kinematics_workspace_entry_json())
    workspace_entry_direct = json.loads(
        hala_robotics_kinematics_asset_document_read("workspace_entry")
    )
    planning_template = hala_robotics_kinematics_asset_document_find("template_planning_control")
    planning_sample = hala_robotics_kinematics_asset_document_find("sample_planning_control")
    legacy_dynamics_sample = hala_robotics_kinematics_asset_document_find("sample_dynamics")
    planning_template_json = json.loads(
        hala_robotics_kinematics_asset_document_read("template_planning_control")
    )
    legacy_dynamics_template_path = (
        "rsrc/hala-robotics/templates/robotics_kinematics_planning_control_template.json"
    )

    assert [item.asset_id for item in asset_documents] == [
        "foundation_packet",
        "workspace_entry",
        "sample_teaching",
        "sample_planning_control",
        "sample_sensor_loading",
        "template_teaching",
        "template_sensor_loading",
        "template_planning_control",
        "performance_baseline",
        "hardware_promotion",
        "external_bridge_exit",
    ]
    assert tuple(item.asset_path for item in asset_documents) == asset_paths
    assert planning_sample is not None
    assert legacy_dynamics_sample == planning_sample
    assert hala_robotics_kinematics_asset_document("template_planning_control") == planning_template
    assert hala_robotics_kinematics_asset_document("sample_dynamics") == planning_sample
    assert hala_robotics_kinematics_asset_document("missing_asset") is None
    assert planning_template is not None
    assert (
        planning_template.asset_path
        == "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json"
    )
    assert legacy_dynamics_template_path not in asset_paths
    assert foundation_packet == foundation_packet_direct
    assert foundation_packet["workspace_entry_id"] == "workspace_entry.robotics_kinematics_foundation"
    assert workspace_entry == workspace_entry_direct
    assert workspace_entry["entry_id"] == foundation_packet["workspace_entry_id"]
    assert workspace_entry["workspace_handoffs"][0]["route_id"] == (
        "robotics.kinematics.desktop_workspace_entry"
    )
    assert workspace_entry["workspace_handoffs"][0]["public_sample_ids"] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert planning_template_json["template_id"] == "robotics_kinematics_dynamics_replay"
    assert workspace_entry["public_sample_packages"][0]["package_inventory"]["result"]["payload_assets"] == [
        "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object",
        "robot_and_task_result_object_package/teaching_planar_2r/explain_report",
    ]
    assert workspace_entry["public_sample_packages"][0]["package_inventory"]["cache"]["payload_assets"] == [
        "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table",
        "planning_and_perception_cache_package/teaching_planar_2r/pose_record",
    ]
    assert workspace_entry["public_sample_packages"][0]["package_inventory"]["scenario"]["payload_assets"] == [
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json"
    ]
    assert workspace_entry["result_cache_scenario_packages"][0]["result_package"]["package_kind"] == (
        "result_object_package"
    )
    assert workspace_entry["result_cache_scenario_packages"][0]["cache_package"]["package_path"] == (
        "robotics/planning-cache/teaching_planar_2r"
    )
    assert workspace_entry["result_cache_scenario_packages"][0]["scenario_package"][
        "payload_assets"
    ] == [
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json"
    ]

    with pytest.raises(KeyError):
        hala_robotics_kinematics_asset_document_read("missing_asset")


def test_performance_profile_and_bridge_exit_contracts_lock_internal_validation_boundary() -> None:
    baseline = hala_robotics_kinematics_performance_baseline()
    hardware_evaluation_lanes = hala_robotics_kinematics_hardware_evaluation_lanes()
    hardware_evaluation_lane_entries = hala_robotics_kinematics_hardware_evaluation_lane_entries()
    hardware_profile = hala_robotics_kinematics_hardware_promotion_profile()
    hardware_lanes = hala_robotics_kinematics_hardware_promotion_lanes()
    bridge_exit = hala_robotics_kinematics_bridge_exit_plan()

    assert baseline.profile_id == "foundation_frozen_cpu_baseline"
    assert baseline.stage == RoboticsKinematicsStage.FOUNDATION_FREEZE
    assert baseline.hardware_lane == "self_hosted_c11_reference"
    assert baseline.per_case_runtime_us_budget == 5000.0
    assert baseline.single_pose_capture_target_us == 2000.0
    assert baseline.batch_forward_reference_size == 256
    assert baseline.condition_metric_id == "reciprocal_nonzero_jacobian_condition"
    assert baseline.rotation_drift_budget == 1.0e-9
    assert baseline.coverage == ("teaching_planar_2r", "dynamics_replay_3r", "sensor_mount_rp")

    assert hardware_profile.profile_id == "hardware_promotion_evaluation"
    assert hardware_profile.stage == RoboticsKinematicsStage.PERFORMANCE_CLOSURE
    assert hardware_profile.reference_lane == "self_hosted_c11_reference"
    assert hardware_evaluation_lanes == (
        "self_hosted_c11_reference",
        "avx2_batch_forward_kinematics",
        "avx512_collision_batch",
        "cuda_perception_trajectory_batch",
    )
    assert hardware_evaluation_lane_entries == tuple(
        RoboticsKinematicsHardwareEvaluationLaneEntry(value=lane_id)
        for lane_id in hardware_evaluation_lanes
    )
    assert tuple(entry.value for entry in hardware_evaluation_lane_entries) == hardware_evaluation_lanes
    assert hala_robotics_kinematics_hardware_evaluation_lane_count() == len(
        hardware_evaluation_lanes
    )
    assert hala_robotics_kinematics_hardware_evaluation_lane_at(0) == hardware_evaluation_lanes[0]
    assert hala_robotics_kinematics_hardware_evaluation_lane_at(3) == hardware_evaluation_lanes[3]
    assert hala_robotics_kinematics_hardware_evaluation_lane_at(-1) is None
    assert (
        hala_robotics_kinematics_hardware_evaluation_lane_at(len(hardware_evaluation_lanes))
        is None
    )
    assert (
        hala_robotics_kinematics_hardware_evaluation_lane_find("cuda_perception_trajectory_batch")
        == hardware_evaluation_lanes[3]
    )
    assert hala_robotics_kinematics_hardware_evaluation_lane_find("missing_lane") is None
    assert [lane.lane_id for lane in hardware_lanes] == [
        "avx2_batch_forward_kinematics",
        "avx512_collision_batch",
        "cuda_perception_trajectory_batch",
    ]
    assert all(
        lane.commitment_level == RoboticsKinematicsCommitmentLevel.VALIDATION
        for lane in hardware_lanes
    )
    assert (
        hala_robotics_kinematics_hardware_promotion_lane_find("cuda_perception_trajectory_batch")
        == hardware_lanes[2]
    )
    assert hala_robotics_kinematics_hardware_promotion_lane_find("missing_lane") is None
    assert "batch forward kinematics" in hardware_lanes[0].promotion_condition
    assert "multi-sensor fusion" in hardware_lanes[1].promotion_condition
    assert "trajectory batch workloads" in hardware_lanes[2].promotion_condition

    assert bridge_exit.plan_id == "robotics_kinematics_external_reference_exit"
    assert bridge_exit.scope == "workflow references and interpretation thresholds only"
    assert bridge_exit.references == (
        "ROS 2 workflow",
        "MATLAB Robotics System Toolbox",
        "Isaac Sim",
    )
    assert "self-owned implementations" in bridge_exit.replacement_plan
    assert "external-library or external-format assumptions" in bridge_exit.exit_condition


def test_workspace_entry_public_sample_inventory_and_packages_lock_machine_entry_surface() -> None:
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    route_contracts = hala_robotics_kinematics_workspace_entry_routes()
    workspace_handoffs = hala_robotics_kinematics_workspace_handoffs()
    public_sample_contracts = hala_robotics_kinematics_public_sample_contracts()
    public_sample_packages = hala_robotics_kinematics_public_sample_packages()
    public_sample_inventory = hala_robotics_kinematics_public_sample_inventory()

    assert workspace_entry.entry_id == "workspace_entry.robotics_kinematics_foundation"
    assert workspace_entry.integration_targets == (
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    )
    assert hala_robotics_kinematics_workspace_entry_route_count() == 3
    assert [route.target for route in route_contracts] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]
    assert hala_robotics_kinematics_workspace_entry_route_at(1) == route_contracts[1]
    assert hala_robotics_kinematics_workspace_entry_route_at(-1) is None
    assert (
        hala_robotics_kinematics_workspace_entry_route(
            "robotics.kinematics.desktop_workspace_entry"
        )
        == route_contracts[0]
    )
    assert hala_robotics_kinematics_workspace_entry_route_find(
        "robotics.kinematics.desktop_workspace_entry"
    ) == route_contracts[0]

    assert hala_robotics_kinematics_workspace_handoff_count() == 3
    assert [handoff.target for handoff in workspace_handoffs] == [
        "desktop_workspace",
        "task_scheduler",
        "project_engineering_space",
    ]
    assert workspace_entry.workspace_handoffs == workspace_handoffs
    assert workspace_entry.public_sample_inventory == public_sample_inventory
    assert workspace_entry.foundation_packet.public_sample_inventory == public_sample_inventory
    assert hala_robotics_kinematics_workspace_handoff_at(1) == workspace_handoffs[1]
    assert hala_robotics_kinematics_workspace_handoff_at(-1) is None
    assert hala_robotics_kinematics_workspace_handoff_find(
        "robotics.kinematics.task_scheduler_handoff"
    ) == workspace_handoffs[1]
    assert (
        hala_robotics_kinematics_workspace_handoff_for_target("project_engineering_space")
        == workspace_handoffs[2]
    )
    assert all(
        hala_robotics_kinematics_workspace_handoff_ready(handoff)
        for handoff in workspace_handoffs
    )
    assert workspace_handoffs[0].route_id == route_contracts[0].route_id
    assert workspace_handoffs[0].public_sample_ids == tuple(
        contract.sample_id for contract in public_sample_contracts
    )
    assert workspace_handoffs[0].diagnostic_tags == (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
        "robotics.kinematics.workspace_entry_ready",
    )

    assert hala_robotics_kinematics_public_sample_contract_count() == 3
    assert hala_robotics_kinematics_public_sample_contract_at(2) == public_sample_contracts[2]
    assert hala_robotics_kinematics_public_sample_contract_find(
        "robotics_kinematics_dynamics_case_v1"
    ) == public_sample_contracts[1]
    assert [contract.sample_id for contract in public_sample_contracts] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]

    assert hala_robotics_kinematics_public_sample_package_count() == 3
    assert hala_robotics_kinematics_public_sample_package_at(0) == public_sample_packages[0]
    assert hala_robotics_kinematics_public_sample_package_at(-1) is None
    assert hala_robotics_kinematics_public_sample_package_build(1) == public_sample_packages[1]
    assert hala_robotics_kinematics_public_sample_package_find(
        "robotics_kinematics_sensor_case_v1"
    ) == public_sample_packages[2]
    assert public_sample_packages[0].result_package.payload_assets == (
        "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object",
        "robot_and_task_result_object_package/teaching_planar_2r/explain_report",
    )
    assert public_sample_packages[0].cache_package.payload_assets == (
        "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table",
        "planning_and_perception_cache_package/teaching_planar_2r/pose_record",
    )
    assert public_sample_packages[0].scenario_package.payload_assets == (
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    )

    assert hala_robotics_kinematics_public_sample_inventory_count() == 3
    assert hala_robotics_kinematics_public_sample_inventory_at(0) == public_sample_inventory[0]
    assert hala_robotics_kinematics_public_sample_inventory_at(-1) is None
    assert (
        hala_robotics_kinematics_public_sample_inventory_entry(
            "robotics_kinematics_dynamics_case_v1"
        )
        == public_sample_inventory[1]
    )
    assert hala_robotics_kinematics_public_sample_inventory_entry("missing_sample") is None
    assert hala_robotics_kinematics_public_sample_inventory_find(
        "robotics_kinematics_dynamics_case_v1"
    ) == public_sample_inventory[1]
    assert [item.sample_name for item in public_sample_inventory] == [
        "teaching_planar_2r",
        "dynamics_replay_3r",
        "sensor_mount_rp",
    ]
    assert all(item.ready_for_freeze for item in public_sample_inventory)
    assert public_sample_inventory[0].result_payload_assets == (
        "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object",
        "robot_and_task_result_object_package/teaching_planar_2r/explain_report",
    )
    assert public_sample_inventory[0].cache_payload_assets == (
        "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table",
        "planning_and_perception_cache_package/teaching_planar_2r/pose_record",
    )
    assert public_sample_inventory[0].scenario_payload_assets == (
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
    )
    assert workspace_entry.stage_manifest == workspace_entry.foundation_packet.stage_manifest
    assert workspace_entry.public_sample_assets == tuple(
        item.asset_path for item in public_sample_packages
    )
    assert tuple(item.asset_path for item in public_sample_packages) == workspace_entry.asset_inventory[
        "public_sample_assets"
    ]
    assert tuple(item.asset_path for item in workspace_entry.template_assets) == (
        "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
        "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
        "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
    )
    assert workspace_entry.asset_inventory["route_contracts"][
        "robotics.kinematics.desktop_workspace_entry"
    ] == {
        "target": "desktop_workspace",
        "package_kinds": (
            "robot_and_task_result_object_package",
            "planning_and_perception_cache_package",
            "industry_scene_and_regression_package",
        ),
        "required_objects": (
            "kinematics_object",
            "joint_parameter_table",
            "pose_record",
            "explain_report",
        ),
    }
    assert workspace_entry.asset_inventory["workspace_handoffs"][
        "robotics.kinematics.desktop_workspace_handoff"
    ]["public_sample_ids"] == (
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    )
    assert workspace_entry.asset_inventory["public_sample_inventory"][
        "robotics_kinematics_teaching_case_v1"
    ] == {
        "sample_name": "teaching_planar_2r",
        "template_id": "robotics_kinematics_teaching",
        "asset_path": "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        "ready_for_freeze": True,
        "bridge_scope": "workflow_references_and_thresholds_only",
        "entry_targets": (
            "desktop_workspace",
            "task_scheduler",
            "project_engineering_space",
        ),
        "result_package_path": "robotics/task-results/teaching_planar_2r",
        "result_payload_assets": (
            "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object",
            "robot_and_task_result_object_package/teaching_planar_2r/explain_report",
        ),
        "cache_package_path": "robotics/planning-cache/teaching_planar_2r",
        "cache_payload_assets": (
            "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table",
            "planning_and_perception_cache_package/teaching_planar_2r/pose_record",
        ),
        "scenario_package_path": "robotics/regression-samples/teaching_planar_2r",
        "scenario_payload_assets": (
            "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        ),
    }


def test_public_sample_manifest_exports_freeze_objects_and_package_routes() -> None:
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    manifests = hala_robotics_kinematics_public_sample_manifests()
    teaching_manifest = hala_robotics_kinematics_public_sample_manifest_at(0)
    sensor_manifest = hala_robotics_kinematics_public_sample_manifest_find(
        "robotics_kinematics_sensor_case_v1"
    )
    teaching_json = json.loads(
        hala_robotics_kinematics_public_sample_manifest_json(
            "robotics_kinematics_teaching_case_v1"
        )
    )

    assert hala_robotics_kinematics_public_sample_manifest_count() == len(manifests) == 3
    assert workspace_entry.public_sample_manifests == manifests
    assert hala_robotics_kinematics_public_sample_manifest_at(-1) is None
    assert teaching_manifest == manifests[0]
    assert isinstance(teaching_manifest, RoboticsKinematicsPublicSampleManifest)
    assert hala_robotics_kinematics_public_sample_manifest(
        "robotics_kinematics_sensor_case_v1"
    ) == sensor_manifest
    assert teaching_manifest is not None
    assert teaching_manifest.manifest_id == "robotics_kinematics_teaching_case_v1.manifest"
    assert teaching_manifest.workspace_entry_id == "workspace_entry.robotics_kinematics_foundation"
    assert teaching_manifest.required_objects == (
        "kinematics_object",
        "joint_parameter_table",
        "pose_record",
        "explain_report",
    )
    assert teaching_manifest.joint_parameter_table == teaching_manifest.kinematics_object.joint_parameter_table
    assert teaching_manifest.result_cache_scenario_package == (
        hala_robotics_kinematics_result_cache_scenario_package_find(
            "robotics_kinematics_teaching_case_v1"
        )
    )
    assert sensor_manifest is not None
    assert sensor_manifest.sample_name == "sensor_mount_rp"
    assert sensor_manifest.ready_for_freeze
    assert sensor_manifest.bridge_scope == "workflow_references_and_thresholds_only"
    assert sensor_manifest.result_package.package_path == "robotics/task-results/sensor_mount_rp"
    assert sensor_manifest.cache_package.package_path == "robotics/planning-cache/sensor_mount_rp"
    assert sensor_manifest.scenario_package.package_path == "robotics/regression-samples/sensor_mount_rp"

    assert teaching_json["object_type"] == "hala.robotics_kinematics_public_sample_manifest"
    assert teaching_json["sample_id"] == "robotics_kinematics_teaching_case_v1"
    assert teaching_json["sample_name"] == "teaching_planar_2r"
    assert teaching_json["workspace_entry_id"] == "workspace_entry.robotics_kinematics_foundation"
    assert teaching_json["required_objects"] == [
        "kinematics_object",
        "joint_parameter_table",
        "pose_record",
        "explain_report",
    ]
    assert teaching_json["kinematics_object"]["asset_path"] == (
        "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object"
    )
    assert teaching_json["joint_parameter_table"]["asset_path"] == (
        "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table"
    )
    assert teaching_json["pose_record"]["asset_path"] == (
        "planning_and_perception_cache_package/teaching_planar_2r/pose_record"
    )
    assert teaching_json["explain_report"]["asset_path"] == (
        "robot_and_task_result_object_package/teaching_planar_2r/explain_report"
    )
    assert teaching_json["result_package"]["package_path"] == "robotics/task-results/teaching_planar_2r"
    assert teaching_json["cache_package"]["package_path"] == "robotics/planning-cache/teaching_planar_2r"
    assert teaching_json["scenario_package"]["package_path"] == (
        "robotics/regression-samples/teaching_planar_2r"
    )
    assert teaching_json["result_cache_scenario_package"]["scenario_package"]["payload_assets"] == [
        "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json"
    ]
    assert workspace_entry.asset_inventory["public_sample_manifests"][
        "robotics_kinematics_teaching_case_v1"
    ] == {
        "sample_name": "teaching_planar_2r",
        "template_id": "robotics_kinematics_teaching",
        "reference_profile": "ros2_workflow_reference",
        "ready_for_freeze": True,
        "workspace_entry_id": "workspace_entry.robotics_kinematics_foundation",
        "required_objects": (
            "kinematics_object",
            "joint_parameter_table",
            "pose_record",
            "explain_report",
        ),
        "bridge_scope": "workflow_references_and_thresholds_only",
        "integration_targets": (
            "desktop_workspace",
            "task_scheduler",
            "project_engineering_space",
        ),
        "result_package_path": "robotics/task-results/teaching_planar_2r",
        "cache_package_path": "robotics/planning-cache/teaching_planar_2r",
        "scenario_package_path": "robotics/regression-samples/teaching_planar_2r",
    }

    with pytest.raises(KeyError):
        hala_robotics_kinematics_public_sample_manifest_json("missing_manifest")


def test_result_cache_scenario_package_facade_locks_frozen_package_contracts() -> None:
    foundation_packet = hala_robotics_kinematics_foundation_packet()
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    public_sample_packages = hala_robotics_kinematics_public_sample_packages()
    result_cache_scenario_packages = hala_robotics_kinematics_result_cache_scenario_packages()

    assert foundation_packet.result_cache_scenario_packages == result_cache_scenario_packages
    assert workspace_entry.result_cache_scenario_packages == result_cache_scenario_packages
    assert hala_robotics_kinematics_result_cache_scenario_package_count() == 3
    assert hala_robotics_kinematics_result_cache_scenario_package_at(1) == (
        result_cache_scenario_packages[1]
    )
    assert hala_robotics_kinematics_result_cache_scenario_package_at(-1) is None
    assert hala_robotics_kinematics_result_cache_scenario_package_find(
        "robotics_kinematics_sensor_case_v1"
    ) == result_cache_scenario_packages[2]
    assert hala_robotics_kinematics_result_cache_scenario_package_find("missing_sample") is None
    assert all(
        hala_robotics_kinematics_result_cache_scenario_package_ready(package)
        for package in result_cache_scenario_packages
    )
    assert result_cache_scenario_packages[0].result_package.package_kind == (
        RoboticsKinematicsPackageKind.RESULT
    )
    assert result_cache_scenario_packages[0].cache_package.package_kind == (
        RoboticsKinematicsPackageKind.CACHE
    )
    assert result_cache_scenario_packages[0].scenario_package.package_kind == (
        RoboticsKinematicsPackageKind.SCENARIO
    )
    assert result_cache_scenario_packages[0].result_package.payload_assets == (
        public_sample_packages[0].result_package.payload_assets
    )
    assert result_cache_scenario_packages[0].cache_package.payload_assets == (
        public_sample_packages[0].cache_package.payload_assets
    )
    assert result_cache_scenario_packages[0].scenario_package.payload_assets == (
        public_sample_packages[0].scenario_package.payload_assets
    )
    assert workspace_entry.asset_inventory["result_cache_scenario_packages"][
        "robotics_kinematics_teaching_case_v1"
    ] == {
        "sample_name": "teaching_planar_2r",
        "template_id": "robotics_kinematics_teaching",
        "asset_path": "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
        "ready_for_freeze": True,
        "bridge_scope": "workflow_references_and_thresholds_only",
        "entry_targets": (
            "desktop_workspace",
            "task_scheduler",
            "project_engineering_space",
        ),
        "result_package": {
            "package_kind": "result_object_package",
            "package_path": "robotics/task-results/teaching_planar_2r",
            "payload_assets": (
                "robot_and_task_result_object_package/teaching_planar_2r/kinematics_object",
                "robot_and_task_result_object_package/teaching_planar_2r/explain_report",
            ),
        },
        "cache_package": {
            "package_kind": "cache_package",
            "package_path": "robotics/planning-cache/teaching_planar_2r",
            "payload_assets": (
                "planning_and_perception_cache_package/teaching_planar_2r/joint_parameter_table",
                "planning_and_perception_cache_package/teaching_planar_2r/pose_record",
            ),
        },
        "scenario_package": {
            "package_kind": "scenario_package",
            "package_path": "robotics/regression-samples/teaching_planar_2r",
            "payload_assets": (
                "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
            ),
        },
    }


def test_workflow_default_public_sample_entry_points_freeze_explicit_workflow_routes() -> None:
    workspace_entry = hala_robotics_kinematics_foundation_workspace_entry()
    expected = {
        "robot_modeling_and_task_boundary_confirmation": (
            "robotics_kinematics_teaching_case_v1",
            "teaching_planar_2r",
            "robotics_kinematics_teaching",
        ),
        "scene_asset_and_sensor_loading": (
            "robotics_kinematics_sensor_case_v1",
            "sensor_mount_rp",
            "robotics_kinematics_sensor_mount",
        ),
        "planning_strategy_and_control_configuration": (
            "robotics_kinematics_dynamics_case_v1",
            "dynamics_replay_3r",
            "robotics_kinematics_dynamics_replay",
        ),
    }

    for workflow_id, (sample_id, sample_name, template_id) in expected.items():
        contract = hala_robotics_kinematics_default_public_sample_contract_for_workflow(workflow_id)
        package = hala_robotics_kinematics_default_public_sample_package_for_workflow(workflow_id)
        manifest = hala_robotics_kinematics_default_public_sample_manifest_for_workflow(workflow_id)
        bundle = hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow(
            workflow_id,
            "desktop_workspace",
        )

        assert hala_robotics_kinematics_default_public_sample_id_for_workflow(workflow_id) == sample_id
        assert contract is not None
        assert package is not None
        assert manifest is not None
        assert contract.sample_id == sample_id
        assert package.sample_id == sample_id
        assert manifest.sample_id == sample_id
        assert contract.sample_name == sample_name
        assert package.scenario == manifest.scenario
        assert contract.template_id == template_id
        assert manifest.template_id == template_id
        assert bundle.manifest == manifest
        assert bundle.target == "desktop_workspace"
        assert hala_robotics_kinematics_workspace_handoff_bundle_ready(bundle)
        assert workspace_entry.asset_inventory["workflow_default_public_samples"][workflow_id] == {
            "sample_id": sample_id,
            "sample_name": sample_name,
            "workflow_role": manifest.workflow_role,
            "template_id": template_id,
            "integration_targets": (
                "desktop_workspace",
                "task_scheduler",
                "project_engineering_space",
            ),
            "result_package_path": manifest.result_package.package_path,
            "cache_package_path": manifest.cache_package.package_path,
            "scenario_package_path": manifest.scenario_package.package_path,
        }

    assert hala_robotics_kinematics_default_public_sample_id_for_workflow("missing_workflow") is None
    assert hala_robotics_kinematics_default_public_sample_contract_for_workflow("missing_workflow") is None
    assert hala_robotics_kinematics_default_public_sample_package_for_workflow("missing_workflow") is None
    assert hala_robotics_kinematics_default_public_sample_manifest_for_workflow("missing_workflow") is None
    with pytest.raises(KeyError, match="unknown robotics kinematics workflow entry"):
        hala_robotics_kinematics_default_public_sample_workspace_handoff_bundle_for_workflow(
            "missing_workflow",
            "desktop_workspace",
        )


def test_workflow_entry_request_binds_workflow_to_whole_machine_packages() -> None:
    request = hala_robotics_kinematics_workflow_entry_request_build(
        "planning_strategy_and_control_configuration",
        "project_engineering_space",
    )
    payload = json.loads(
        hala_robotics_kinematics_workflow_entry_request_json(
            "planning_strategy_and_control_configuration",
            "project_engineering_space",
        )
    )

    assert isinstance(request, RoboticsKinematicsWorkflowEntryRequest)
    assert request.request_id == (
        "planning_strategy_and_control_configuration@project_engineering_space"
    )
    assert request.workflow_id == "planning_strategy_and_control_configuration"
    assert request.target == "project_engineering_space"
    assert request.sample_id == "robotics_kinematics_dynamics_case_v1"
    assert request.sample_name == "dynamics_replay_3r"
    assert request.entry_id == "workspace_entry.robotics_kinematics_foundation"
    assert request.route_id == "robotics.kinematics.project_engineering_space_entry"
    assert request.handoff_id == "robotics.kinematics.project_engineering_space_handoff"
    assert request.required_objects == (
        "kinematics_object",
        "joint_parameter_table",
        "pose_record",
        "explain_report",
    )
    assert request.result_package_path == "robotics/task-results/dynamics_replay_3r"
    assert request.cache_package_path == "robotics/planning-cache/dynamics_replay_3r"
    assert request.scenario_package_path == "robotics/regression-samples/dynamics_replay_3r"
    assert request.bridge_scope == "workflow_references_and_thresholds_only"
    assert request.ready_for_dispatch
    assert request.diagnostics[-1].code == "robotics_kinematics_workflow_entry_request_ready"
    assert payload["object_type"] == "hala.robotics_kinematics_workflow_entry_request"
    assert payload["sample_id"] == request.sample_id
    assert payload["ready_for_dispatch"] is True

    with pytest.raises(KeyError, match="unknown robotics kinematics workflow entry"):
        hala_robotics_kinematics_workflow_entry_request_build(
            "missing_workflow",
            "desktop_workspace",
        )

    with pytest.raises(KeyError, match="unknown robotics kinematics workspace handoff target"):
        hala_robotics_kinematics_workflow_entry_request_build(
            "planning_strategy_and_control_configuration",
            "missing_target",
        )


def test_workspace_handoff_bundle_builders_round_trip_public_manifest_json() -> None:
    manifest = hala_robotics_kinematics_public_sample_manifest_find(
        "robotics_kinematics_sensor_case_v1"
    )
    manifest_json = hala_robotics_kinematics_public_sample_manifest_json(
        "robotics_kinematics_sensor_case_v1"
    )

    assert manifest is not None

    bundle = hala_robotics_kinematics_workspace_handoff_bundle_build(
        manifest.sample_id,
        "task_scheduler",
    )
    from_manifest = hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(
        manifest,
        "task_scheduler",
    )
    from_json = hala_robotics_kinematics_workspace_handoff_bundle_from_manifest_json(
        manifest_json,
        "task_scheduler",
    )

    assert isinstance(bundle, RoboticsKinematicsWorkspaceHandoffBundle)
    assert bundle == from_manifest == from_json
    assert hala_robotics_kinematics_workspace_handoff_bundle_ready(bundle)
    assert bundle.bundle_id == "robotics_kinematics_sensor_case_v1@task_scheduler"
    assert bundle.entry_id == "workspace_entry.robotics_kinematics_foundation"
    assert bundle.target == "task_scheduler"
    assert bundle.route.route_id == "robotics.kinematics.task_scheduler_entry"
    assert bundle.handoff.handoff_id == "robotics.kinematics.task_scheduler_handoff"
    assert bundle.manifest.sample_name == "sensor_mount_rp"
    assert bundle.result_cache_scenario_package.result_package.package_path == (
        "robotics/task-results/sensor_mount_rp"
    )
    assert bundle.result_cache_scenario_package.cache_package.package_path == (
        "robotics/planning-cache/sensor_mount_rp"
    )
    assert bundle.result_cache_scenario_package.scenario_package.package_path == (
        "robotics/regression-samples/sensor_mount_rp"
    )
    assert bundle.diagnostics[0].code == "robotics_kinematics_workspace_handoff_bundle_ready"


def test_workspace_handoff_bundle_rejects_target_and_manifest_drift() -> None:
    manifest = hala_robotics_kinematics_public_sample_manifest_find(
        "robotics_kinematics_teaching_case_v1"
    )
    manifest_payload = json.loads(
        hala_robotics_kinematics_public_sample_manifest_json(
            "robotics_kinematics_teaching_case_v1"
        )
    )

    assert manifest is not None

    with pytest.raises(ValueError, match="does not target workspace handoff"):
        hala_robotics_kinematics_workspace_handoff_bundle_from_manifest(
            replace(manifest, integration_targets=("desktop_workspace",)),
            "task_scheduler",
        )

    manifest_payload["asset_path"] = "rsrc/hala-robotics/freeze-stage/drifted.json"
    with pytest.raises(ValueError, match="drifts from the frozen workspace-entry contract"):
        hala_robotics_kinematics_workspace_handoff_bundle_from_manifest_json(
            json.dumps(manifest_payload, sort_keys=True),
            "desktop_workspace",
        )

    with pytest.raises(KeyError, match="unknown robotics kinematics workspace handoff target"):
        hala_robotics_kinematics_workspace_handoff_bundle_build(
            "robotics_kinematics_teaching_case_v1",
            "missing_target",
        )


def test_indexed_sample_entry_points_and_acceptance_reports_keep_public_samples_runnable() -> None:
    teaching_object, teaching_case = hala_robotics_kinematics_sample_by_index(0)
    dynamics_object, dynamics_case = hala_robotics_kinematics_sample_by_index(1)
    sensor_object, sensor_case = hala_robotics_kinematics_sample_by_index(2)
    planning_object, planning_case = hala_robotics_kinematics_sample_planning_control()
    legacy_dynamics_object, legacy_dynamics_case = hala_robotics_kinematics_sample_dynamics()
    dynamics_summary = hala_robotics_kinematics_run_acceptance_case_by_index(1)
    sensor_summary, sensor_report = hala_robotics_kinematics_run_acceptance_case_by_index(
        2,
        include_report=True,
    )

    assert teaching_object.object_id == "teaching_planar_2r"
    assert teaching_case.case_id == "robotics_kinematics_teaching_case_v1"
    assert dynamics_object.object_id == "dynamics_replay_3r"
    assert dynamics_case.template_id == "robotics_kinematics_dynamics_replay"
    assert dynamics_case.builder == "hala_robotics_kinematics_sample_dynamics"
    assert planning_object.object_id == dynamics_object.object_id
    assert planning_case.case_id == dynamics_case.case_id
    assert legacy_dynamics_object.object_id == dynamics_object.object_id
    assert legacy_dynamics_case.case_id == dynamics_case.case_id
    assert sensor_object.object_id == "sensor_mount_rp"
    assert sensor_case.template_id == "robotics_kinematics_sensor_mount"
    assert dynamics_summary.passes_functionality
    assert dynamics_summary.passes_numerical_stability
    assert dynamics_summary.passes_performance
    assert sensor_summary.case_count == 1
    assert sensor_summary.passed_case_count == 1
    assert sensor_report.template_id == sensor_case.template_id
    assert sensor_report.ready_for_freeze

    with pytest.raises(IndexError):
        hala_robotics_kinematics_sample_by_index(3)

    with pytest.raises(IndexError):
        hala_robotics_kinematics_run_acceptance_case_by_index(3)

    with pytest.raises(IndexError):
        hala_robotics_kinematics_public_sample_package_build(3)
