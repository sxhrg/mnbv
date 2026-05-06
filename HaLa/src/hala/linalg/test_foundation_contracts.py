import numpy as np

import hala.linalg as linalg
import hala.linalg.foundation as foundation_module

from hala.linalg import (
    dense_linalg_backend_report,
    dense_linalg_acceptance_case,
    dense_linalg_acceptance_case_ids,
    dense_linalg_acceptance_case_result,
    dense_linalg_acceptance_case_results,
    dense_linalg_acceptance_cases,
    dense_linalg_internal_validation_capability_ids,
    dense_linalg_capability_contracts_for_shared_foundation_dependency,
    dense_linalg_capability_contracts_for_workflow_lane,
    dense_linalg_external_bridge_ids,
    dense_linalg_external_bridge_policies,
    dense_linalg_external_bridge_policy,
    dense_linalg_external_bridge_plan,
    dense_linalg_external_bridge_plans,
    dense_linalg_external_bridge_plans_for_replacement_stage,
    dense_linalg_external_bridge_plans_for_scope,
    dense_linalg_foundation_asset_status,
    dense_linalg_foundation_asset_statuses,
    dense_linalg_foundation_blocking_items,
    dense_linalg_foundation_freeze_checklist,
    dense_linalg_foundation_freeze_checklist_for_workflow,
    dense_linalg_foundation_gate_status,
    dense_linalg_foundation_promotion_ready,
    dense_linalg_foundation_readiness,
    dense_linalg_foundation_status_summary,
    dense_linalg_formal_objects_for_workflow_lane,
    dense_linalg_public_capability_ids,
    dense_linalg_public_regression_samples,
    dense_linalg_regression_sample_formal_object_record,
    dense_linalg_regression_sample_formal_object_record_map,
    dense_linalg_regression_sample_formal_object_records,
    dense_linalg_regression_sample_package_record,
    dense_linalg_regression_sample_package_record_map,
    dense_linalg_regression_sample_package_records,
    dense_linalg_regression_sample,
    dense_linalg_regression_sample_ids,
    dense_linalg_regression_samples,
    dense_linalg_shared_writeback_items_for_shared_foundation_area,
    dense_linalg_shared_writeback_items_for_workflow_lane,
    dense_linalg_public_task_sheet,
    dense_linalg_task_sheet_for_operation,
    dense_linalg_task_sheet_for_required_output,
    dense_linalg_task_sheet_for_role,
    dense_linalg_task_sheet_for_workflow_lane,
    dense_linalg_workflow_contract,
    dense_linalg_workflow_contracts,
    dense_linalg_workflow_contracts_for_entrypoint,
    dense_linalg_workflow_contracts_for_formal_object,
    dense_linalg_workflow_contracts_for_output,
    dense_linalg_workflow_bundle,
    dense_linalg_workflow_ids,
    dense_linalg_loading_workflow_bundle,
    dense_linalg_modeling_workflow_bundle,
    dense_linalg_strategy_workflow_bundle,
    dense_linalg_whole_machine_entry_capability_contracts,
    dense_linalg_workspace_entry,
    dense_linalg_workspace_entry_formal_object_record,
    dense_linalg_workspace_entry_formal_object_record_map,
    dense_linalg_workspace_entry_formal_object_records,
    dense_linalg_workspace_entry_package_record,
    dense_linalg_workspace_entry_package_record_map,
    dense_linalg_workspace_entry_package_records,
    dense_linalg_workspace_route,
    dense_linalg_workspace_route_for_package,
    dense_linalg_workspace_route_for_target,
    dense_linalg_workspace_route_ids,
    dense_linalg_workspace_route_payload_for_package,
    dense_linalg_workspace_route_payload_for_sample,
    dense_linalg_workspace_route_payload_for_target,
    dense_linalg_workspace_route_payload_map_for_sample,
    dense_linalg_workspace_route_payloads_for_sample,
    dense_linalg_workspace_routes,
    dense_linalg_workspace_routes_for_required_object,
)


def test_dense_linalg_regression_sample_query_helpers() -> None:
    sample_ids = dense_linalg_regression_sample_ids()
    public_samples = dense_linalg_public_regression_samples()
    all_samples = dense_linalg_regression_samples()
    workspace_entry = dense_linalg_workspace_entry()

    assert sample_ids == workspace_entry.regression_sample_ids
    assert sample_ids == tuple(sample.sample_id for sample in public_samples)
    assert set(sample_ids).issubset({sample.sample_id for sample in all_samples})

    first_sample_id = sample_ids[0]
    assert dense_linalg_regression_sample(first_sample_id) is not None
    assert dense_linalg_regression_sample(first_sample_id).sample_id == first_sample_id
    assert dense_linalg_regression_sample("missing.sample") is None


def test_dense_linalg_acceptance_case_result_query_helpers() -> None:
    case_ids = dense_linalg_acceptance_case_ids()
    acceptance_cases = dense_linalg_acceptance_cases()
    acceptance_case_results = dense_linalg_acceptance_case_results()

    assert case_ids == tuple(case.case_id for case in acceptance_cases)
    assert case_ids == tuple(item.case.case_id for item in acceptance_case_results)

    first_case_id = case_ids[0]
    case_result = dense_linalg_acceptance_case_result(first_case_id)
    assert case_result is not None
    assert case_result.case == dense_linalg_acceptance_case(first_case_id)
    assert dense_linalg_acceptance_case_result("missing.case") is None


def test_dense_linalg_package_exports_new_query_helpers() -> None:
    expected_exports = {
        "dense_linalg_acceptance_case_result",
        "dense_linalg_acceptance_case_results",
        "dense_linalg_acceptance_cases",
        "dense_linalg_backend_report",
        "dense_linalg_capability_contracts_for_shared_foundation_dependency",
        "dense_linalg_capability_contracts_for_workflow_lane",
        "dense_linalg_external_bridge_ids",
        "dense_linalg_external_bridge_policies",
        "dense_linalg_external_bridge_policy",
        "dense_linalg_external_bridge_plan",
        "dense_linalg_external_bridge_plans",
        "dense_linalg_external_bridge_plans_for_replacement_stage",
        "dense_linalg_external_bridge_plans_for_scope",
        "dense_linalg_foundation_asset_status",
        "dense_linalg_foundation_asset_statuses",
        "dense_linalg_foundation_blocking_items",
        "dense_linalg_foundation_freeze_checklist",
        "dense_linalg_foundation_freeze_checklist_for_workflow",
        "dense_linalg_foundation_gate_status",
        "dense_linalg_foundation_promotion_ready",
        "dense_linalg_foundation_readiness",
        "dense_linalg_foundation_status_summary",
        "dense_linalg_formal_objects_for_workflow_lane",
        "dense_linalg_internal_validation_capability_ids",
        "dense_linalg_public_capability_ids",
        "dense_linalg_public_regression_samples",
        "dense_linalg_regression_sample_formal_object_record",
        "dense_linalg_regression_sample_formal_object_record_map",
        "dense_linalg_regression_sample_formal_object_records",
        "dense_linalg_regression_sample_package_record",
        "dense_linalg_regression_sample_package_record_map",
        "dense_linalg_regression_sample_package_records",
        "dense_linalg_regression_sample",
        "dense_linalg_regression_sample_ids",
        "dense_linalg_regression_samples",
        "dense_linalg_shared_writeback_items_for_shared_foundation_area",
        "dense_linalg_shared_writeback_items_for_workflow_lane",
        "dense_linalg_public_task_sheet",
        "dense_linalg_task_sheet_for_operation",
        "dense_linalg_task_sheet_for_required_output",
        "dense_linalg_task_sheet_for_role",
        "dense_linalg_task_sheet_for_workflow_lane",
        "dense_linalg_workflow_contract",
        "dense_linalg_workflow_contracts",
        "dense_linalg_workflow_contracts_for_entrypoint",
        "dense_linalg_workflow_contracts_for_formal_object",
        "dense_linalg_workflow_contracts_for_output",
        "dense_linalg_workflow_bundle",
        "dense_linalg_workflow_ids",
        "dense_linalg_loading_workflow_bundle",
        "dense_linalg_modeling_workflow_bundle",
        "dense_linalg_strategy_workflow_bundle",
        "dense_linalg_whole_machine_entry_capability_contracts",
        "dense_linalg_workspace_entry_formal_object_record",
        "dense_linalg_workspace_entry_formal_object_record_map",
        "dense_linalg_workspace_entry_formal_object_records",
        "dense_linalg_workspace_entry_package_record",
        "dense_linalg_workspace_entry_package_record_map",
        "dense_linalg_workspace_entry_package_records",
        "dense_linalg_workspace_route",
        "dense_linalg_workspace_route_for_package",
        "dense_linalg_workspace_route_for_target",
        "dense_linalg_workspace_route_ids",
        "dense_linalg_workspace_route_payload_for_package",
        "dense_linalg_workspace_route_payload_for_sample",
        "dense_linalg_workspace_route_payload_for_target",
        "dense_linalg_workspace_route_payload_map_for_sample",
        "dense_linalg_workspace_route_payloads_for_sample",
        "dense_linalg_workspace_routes",
        "dense_linalg_workspace_routes_for_required_object",
        "hala_dense_linalg_foundation_asset_status",
        "hala_dense_linalg_foundation_asset_statuses",
        "hala_dense_linalg_acceptance_case_result",
        "hala_dense_linalg_acceptance_case_results",
        "hala_dense_linalg_acceptance_cases",
        "hala_dense_linalg_capability_contracts_for_shared_foundation_dependency",
        "hala_dense_linalg_capability_contracts_for_workflow_lane",
        "hala_dense_linalg_external_bridge_ids",
        "hala_dense_linalg_external_bridge_policies",
        "hala_dense_linalg_external_bridge_policy",
        "hala_dense_linalg_external_bridge_plan",
        "hala_dense_linalg_external_bridge_plans",
        "hala_dense_linalg_external_bridge_plans_for_replacement_stage",
        "hala_dense_linalg_external_bridge_plans_for_scope",
        "hala_dense_linalg_formal_objects_for_workflow_lane",
        "hala_dense_linalg_foundation_blocking_items",
        "hala_dense_linalg_foundation_freeze_checklist",
        "hala_dense_linalg_foundation_freeze_checklist_for_workflow",
        "hala_dense_linalg_foundation_gate_status",
        "hala_dense_linalg_foundation_promotion_ready",
        "hala_dense_linalg_foundation_readiness",
        "hala_dense_linalg_foundation_status_summary",
        "hala_dense_linalg_internal_validation_capability_ids",
        "hala_dense_linalg_public_capability_ids",
        "hala_dense_linalg_public_regression_samples",
        "hala_dense_linalg_regression_sample_formal_object_record",
        "hala_dense_linalg_regression_sample_formal_object_record_map",
        "hala_dense_linalg_regression_sample_formal_object_records",
        "hala_dense_linalg_regression_sample_package_record",
        "hala_dense_linalg_regression_sample_package_record_map",
        "hala_dense_linalg_regression_sample_package_records",
        "hala_dense_linalg_regression_sample",
        "hala_dense_linalg_regression_sample_ids",
        "hala_dense_linalg_regression_samples",
        "hala_dense_linalg_shared_writeback_items_for_shared_foundation_area",
        "hala_dense_linalg_shared_writeback_items_for_workflow_lane",
        "hala_dense_linalg_public_task_sheet",
        "hala_dense_linalg_task_sheet_for_operation",
        "hala_dense_linalg_task_sheet_for_required_output",
        "hala_dense_linalg_task_sheet_for_role",
        "hala_dense_linalg_task_sheet_for_workflow_lane",
        "hala_dense_linalg_workflow_contract",
        "hala_dense_linalg_workflow_contracts",
        "hala_dense_linalg_workflow_contracts_for_entrypoint",
        "hala_dense_linalg_workflow_contracts_for_formal_object",
        "hala_dense_linalg_workflow_contracts_for_output",
        "hala_dense_linalg_workflow_bundle",
        "hala_dense_linalg_workflow_ids",
        "hala_dense_linalg_loading_workflow_bundle",
        "hala_dense_linalg_modeling_workflow_bundle",
        "hala_dense_linalg_strategy_workflow_bundle",
        "hala_dense_linalg_whole_machine_entry_capability_contracts",
        "hala_dense_linalg_workspace_entry_formal_object_record",
        "hala_dense_linalg_workspace_entry_formal_object_record_map",
        "hala_dense_linalg_workspace_entry_formal_object_records",
        "hala_dense_linalg_workspace_entry_package_record",
        "hala_dense_linalg_workspace_entry_package_record_map",
        "hala_dense_linalg_workspace_entry_package_records",
        "hala_dense_linalg_workspace_route",
        "hala_dense_linalg_workspace_route_for_package",
        "hala_dense_linalg_workspace_route_for_target",
        "hala_dense_linalg_workspace_route_ids",
        "hala_dense_linalg_workspace_route_payload_for_package",
        "hala_dense_linalg_workspace_route_payload_for_sample",
        "hala_dense_linalg_workspace_route_payload_for_target",
        "hala_dense_linalg_workspace_route_payload_map_for_sample",
        "hala_dense_linalg_workspace_route_payloads_for_sample",
        "hala_dense_linalg_workspace_routes",
        "hala_dense_linalg_workspace_routes_for_required_object",
    }

    assert expected_exports.issubset(set(linalg.__all__))
    assert linalg.dense_linalg_regression_sample_ids() == dense_linalg_regression_sample_ids()
    assert tuple(
        item.case.case_id for item in linalg.dense_linalg_acceptance_case_results()
    ) == tuple(item.case.case_id for item in dense_linalg_acceptance_case_results())


def test_dense_linalg_foundation_asset_status_helpers() -> None:
    asset_statuses = dense_linalg_foundation_asset_statuses()
    asset_names = foundation_module.dense_linalg_asset_names()
    backend_report = dense_linalg_backend_report()

    assert "DenseLinalgFoundationAssetStatus" in linalg.__all__
    assert tuple(item.asset_name for item in asset_statuses) == asset_names
    assert all(item.available for item in asset_statuses)

    foundation_packet_status = dense_linalg_foundation_asset_status("foundation_packet")
    assert foundation_packet_status is not None
    assert foundation_packet_status == dense_linalg_foundation_asset_status(
        "dense_linalg_foundation_freeze.json"
    )
    assert foundation_packet_status.asset_path == (
        "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json"
    )
    assert foundation_packet_status.resolved_source in {"native_bridge", "formal_resource_paths"}
    assert dense_linalg_foundation_asset_status("missing.asset") is None
    assert dense_linalg_foundation_asset_status("   ") is None

    asset_sources = backend_report["foundation_asset_sources"]
    asset_availability = backend_report["foundation_asset_availability"]
    backend_statuses = {
        item["asset_name"]: item for item in backend_report["foundation_asset_statuses"]
    }

    assert asset_sources["foundation_packet"] == foundation_packet_status.resolved_source
    assert asset_availability["workspace_entry"] is True
    assert backend_statuses["workspace_entry"]["asset_path"] == (
        "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json"
    )
    assert backend_statuses["workspace_entry"]["available"] is True


def test_dense_linalg_foundation_module_exports_asset_status_helpers() -> None:
    expected_exports = {
        "DenseLinalgFoundationAssetStatus",
        "hala_dense_linalg_foundation_asset_status",
        "hala_dense_linalg_foundation_asset_statuses",
        "dense_linalg_foundation_asset_status",
        "dense_linalg_foundation_asset_statuses",
    }
    asset_name = "foundation_packet"

    assert expected_exports.issubset(set(foundation_module.__all__))

    expected_statuses = foundation_module.dense_linalg_foundation_asset_statuses()
    expected_status = foundation_module.dense_linalg_foundation_asset_status(asset_name)

    assert (
        foundation_module.hala_dense_linalg_foundation_asset_statuses() == expected_statuses
    )
    assert foundation_module.hala_dense_linalg_foundation_asset_status(asset_name) == expected_status
    assert (
        foundation_module.hala_dense_linalg_foundation_asset_status(
            "dense_linalg_foundation_freeze.json"
        )
        == expected_status
    )
    assert foundation_module.hala_dense_linalg_foundation_asset_status("missing.asset") is None


def test_dense_linalg_readiness_and_external_bridge_query_helpers() -> None:
    readiness = dense_linalg_foundation_readiness()
    external_bridges = dense_linalg_external_bridge_plans()
    bridge_ids = dense_linalg_external_bridge_ids()
    bridge_policies = dense_linalg_external_bridge_policies()
    cross_module_bridges = dense_linalg_external_bridge_plans_for_replacement_stage(
        "cross_module_collaboration"
    )
    runtime_scope_bridges = dense_linalg_external_bridge_plans_for_scope("runtime_fallback")

    assert readiness.promotion_ready is True
    assert dense_linalg_foundation_promotion_ready() is True
    assert dense_linalg_foundation_blocking_items() == ()
    assert dense_linalg_foundation_gate_status("public_acceptance_case_pass") is True
    assert dense_linalg_foundation_gate_status("missing.gate") is None
    assert dense_linalg_foundation_gate_status("   ") is None

    assert bridge_ids == tuple(item.bridge_id for item in external_bridges)
    assert {item.bridge_key for item in bridge_policies} == {
        "matlab_linear_algebra",
        "eigen",
        "numpy",
        "blas",
        "lapack",
    }
    assert dense_linalg_external_bridge_plan("numpy_runtime_fallback_bridge") is not None
    assert dense_linalg_external_bridge_policy("numpy") is not None
    assert (
        dense_linalg_external_bridge_policy("numpy").policy
        == "temporary_runtime_fallback_and_validation_only"
    )
    assert dense_linalg_external_bridge_policy("missing.bridge") is None
    assert dense_linalg_external_bridge_policy("  ") is None
    assert {item.bridge_id for item in cross_module_bridges} == {
        "eigen_template_reference",
        "numpy_runtime_fallback_bridge",
    }
    assert {item.bridge_id for item in runtime_scope_bridges} == {
        "numpy_runtime_fallback_bridge"
    }
    assert dense_linalg_external_bridge_plans_for_replacement_stage(" ") == ()
    assert dense_linalg_external_bridge_plans_for_scope(" ") == ()

    expected_exports = {
        "DenseLinalgFoundationFreezeChecklist",
        "DenseLinalgFoundationReadiness",
        "dense_linalg_external_bridge_ids",
        "dense_linalg_external_bridge_policies",
        "dense_linalg_external_bridge_policy",
        "dense_linalg_external_bridge_plans_for_scope",
        "dense_linalg_external_bridge_plans_for_replacement_stage",
        "dense_linalg_foundation_blocking_items",
        "dense_linalg_foundation_freeze_checklist",
        "dense_linalg_foundation_freeze_checklist_for_workflow",
        "dense_linalg_foundation_gate_status",
        "dense_linalg_foundation_promotion_ready",
        "dense_linalg_foundation_readiness",
        "hala_dense_linalg_external_bridge_ids",
        "hala_dense_linalg_external_bridge_policies",
        "hala_dense_linalg_external_bridge_policy",
        "hala_dense_linalg_external_bridge_plans_for_scope",
        "hala_dense_linalg_external_bridge_plans_for_replacement_stage",
        "hala_dense_linalg_foundation_blocking_items",
        "hala_dense_linalg_foundation_freeze_checklist",
        "hala_dense_linalg_foundation_freeze_checklist_for_workflow",
        "hala_dense_linalg_foundation_gate_status",
        "hala_dense_linalg_foundation_promotion_ready",
        "hala_dense_linalg_foundation_readiness",
    }

    assert expected_exports.issubset(set(linalg.__all__))
    assert expected_exports.issubset(set(foundation_module.__all__))
    assert foundation_module.hala_dense_linalg_foundation_readiness() == readiness
    assert (
        foundation_module.hala_dense_linalg_foundation_promotion_ready()
        == dense_linalg_foundation_promotion_ready()
    )
    assert (
        foundation_module.hala_dense_linalg_foundation_blocking_items()
        == dense_linalg_foundation_blocking_items()
    )
    assert (
        foundation_module.hala_dense_linalg_foundation_gate_status("public_acceptance_case_pass")
        == dense_linalg_foundation_gate_status("public_acceptance_case_pass")
    )
    assert foundation_module.hala_dense_linalg_external_bridge_ids() == bridge_ids
    assert foundation_module.hala_dense_linalg_external_bridge_policies() == bridge_policies
    assert (
        foundation_module.hala_dense_linalg_external_bridge_policy("numpy")
        == dense_linalg_external_bridge_policy("numpy")
    )
    assert (
        foundation_module.hala_dense_linalg_external_bridge_plans_for_scope("runtime_fallback")
        == runtime_scope_bridges
    )
    assert (
        foundation_module.hala_dense_linalg_external_bridge_plans_for_replacement_stage(
            "cross_module_collaboration"
        )
        == cross_module_bridges
    )


def test_dense_linalg_foundation_freeze_checklist_helpers() -> None:
    checklist = dense_linalg_foundation_freeze_checklist()
    strategy_checklist = dense_linalg_foundation_freeze_checklist_for_workflow(
        "decomposition_and_solver_strategy_configuration"
    )

    assert checklist.ready is True
    assert checklist.blocking_items == ()
    assert checklist.workflow_id is None
    assert checklist.frozen_object_ids == (
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert set(checklist.workflow_contract_ids) == {
        "matrix_tensor_object_modeling",
        "dense_sparse_preparation_loading",
        "decomposition_and_solver_strategy_configuration",
    }
    assert set(checklist.workspace_route_ids) == {
        "dense_linalg.desktop_workspace_entry",
        "dense_linalg.task_scheduler_entry",
        "dense_linalg.project_space_entry",
    }
    assert "foundation_packet" in checklist.asset_names
    assert checklist.to_workspace_record()["artifact_kind"] == "dense_linalg_freeze_checklist"

    assert strategy_checklist is not None
    assert strategy_checklist.ready is True
    assert strategy_checklist.workflow_id == "decomposition_and_solver_strategy_configuration"
    assert strategy_checklist.required_object_ids == (
        "matrix_property_archive",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert set(strategy_checklist.public_capability_ids) == {
        "matrix_property_archive",
        "workspace_budget_table",
        "result_validation_report",
        "dense_linalg_workspace_entry",
    }
    assert set(strategy_checklist.internal_validation_capability_ids) == {
        "native_symmetric_eigh_path",
        "native_general_eig_path",
        "avx2_small_matrix_lane",
        "avx512_dense_factor_lane",
        "cuda_tensor_contraction_lane",
    }
    assert "task.dense_linalg.research.001" in strategy_checklist.task_ids
    assert "dense_research_svd_rank_drop_4x3" in strategy_checklist.acceptance_case_ids
    assert (
        foundation_module.dense_linalg_foundation_freeze_checklist()
        == checklist
    )
    assert (
        foundation_module.hala_dense_linalg_foundation_freeze_checklist_for_workflow(
            "decomposition_and_solver_strategy_configuration"
        )
        == strategy_checklist
    )
    assert dense_linalg_foundation_freeze_checklist_for_workflow(" ") is None
    assert dense_linalg_foundation_freeze_checklist_for_workflow("missing.workflow") is None


def test_dense_linalg_foundation_status_summary_helpers() -> None:
    summary = dense_linalg_foundation_status_summary()
    readiness = dense_linalg_foundation_readiness()
    workspace_entry = dense_linalg_workspace_entry()
    backend_report = dense_linalg_backend_report()

    assert summary.ready is True
    assert summary.status == "ready"
    assert summary.stage == "foundation_freeze"
    assert summary.version_tag == "dense-linalg.foundation.v1"
    assert summary.promotion_ready is readiness.promotion_ready
    assert summary.workspace_entry_id == workspace_entry.entry_id
    assert summary.workspace_ready is workspace_entry.ready
    assert summary.frozen_object_ids == (
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert summary.workflow_ids == dense_linalg_workflow_ids()
    assert summary.acceptance_case_ids == dense_linalg_acceptance_case_ids()
    assert summary.public_case_count == len(summary.acceptance_case_ids)
    assert summary.passed_case_count == summary.public_case_count
    assert summary.failed_case_ids == ()
    assert summary.gate_statuses == readiness.gate_statuses
    assert set(summary.workspace_route_ids) == set(dense_linalg_workspace_route_ids())
    assert summary.integration_targets == workspace_entry.integration_targets
    assert set(summary.external_bridge_ids) == set(dense_linalg_external_bridge_ids())
    assert summary.external_bridge_exit_ready is True
    assert "foundation_packet" in summary.asset_names
    assert summary.missing_asset_names == ()
    assert summary.blocking_items == ()
    assert summary.to_workspace_record()["artifact_kind"] == "dense_linalg_status_summary"
    assert backend_report["foundation_status"] == summary.status
    assert backend_report["foundation_status_summary"]["workspace_entry_id"] == summary.workspace_entry_id
    assert foundation_module.dense_linalg_foundation_status_summary() == summary
    assert linalg.dense_linalg_foundation_status_summary() == summary


def test_dense_linalg_capability_id_alias_helpers() -> None:
    public_capability_ids = dense_linalg_public_capability_ids()
    internal_validation_capability_ids = (
        dense_linalg_internal_validation_capability_ids()
    )

    assert public_capability_ids == linalg.dense_linalg_public_capability_ids()
    assert public_capability_ids == foundation_module.dense_linalg_public_capability_ids()
    assert public_capability_ids == linalg.dense_linalg_public_capabilities()
    assert "lu" in public_capability_ids
    assert "dense_linalg_workspace_entry" in public_capability_ids

    assert internal_validation_capability_ids == (
        linalg.dense_linalg_internal_validation_capability_ids()
    )
    assert internal_validation_capability_ids == (
        foundation_module.dense_linalg_internal_validation_capability_ids()
    )
    assert internal_validation_capability_ids == (
        linalg.dense_linalg_internal_validation_capabilities()
    )
    assert "native_general_eig_path" in internal_validation_capability_ids
    assert "cuda_tensor_contraction_lane" in internal_validation_capability_ids


def test_dense_linalg_freeze_relationship_query_helpers() -> None:
    strategy_capability_contracts = dense_linalg_capability_contracts_for_workflow_lane(
        "decomposition_and_solver_strategy_configuration"
    )
    memory_capability_contracts = (
        dense_linalg_capability_contracts_for_shared_foundation_dependency(
            "memory.object_pool"
        )
    )
    whole_machine_contracts = dense_linalg_whole_machine_entry_capability_contracts()
    modeling_objects = dense_linalg_formal_objects_for_workflow_lane(
        "matrix_tensor_object_modeling"
    )
    modeling_writeback_items = dense_linalg_shared_writeback_items_for_workflow_lane(
        "matrix_tensor_object_modeling"
    )
    allocator_writeback_items = (
        dense_linalg_shared_writeback_items_for_shared_foundation_area(
            "memory.object_pool"
        )
    )
    workspace_routes = dense_linalg_workspace_routes_for_required_object(
        "workspace_budget_table"
    )
    workflow_contracts = dense_linalg_workflow_contracts_for_formal_object(
        "result_validation_report"
    )
    task_sheet_entries = dense_linalg_task_sheet_for_required_output(
        "workspace_budget_table"
    )

    assert {item.capability_id for item in strategy_capability_contracts} == {
        "matrix_property_archive",
        "workspace_budget_table",
        "result_validation_report",
        "dense_linalg_workspace_entry",
        "native_symmetric_eigh_path",
        "native_general_eig_path",
        "avx2_small_matrix_lane",
        "avx512_dense_factor_lane",
        "cuda_tensor_contraction_lane",
    }
    assert {item.capability_id for item in memory_capability_contracts} == {
        "workspace_budget_table",
        "dense_linalg_workspace_entry",
        "avx2_small_matrix_lane",
        "avx512_dense_factor_lane",
        "cuda_tensor_contraction_lane",
    }
    assert {item.capability_id for item in whole_machine_contracts} == {
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
        "dense_linalg_workspace_entry",
    }
    assert {
        item.object_id for item in modeling_objects
    } == {"matrix_property_archive", "layout_descriptor"}
    assert {item.item_id for item in modeling_writeback_items} == {
        "writeback.matrix_property_archive_contract",
        "writeback.layout_descriptor_and_sparse_materialization_diagnostics",
    }
    assert [item.item_id for item in allocator_writeback_items] == [
        "writeback.workspace_allocator_budget_templates"
    ]
    assert {item.route_id for item in workspace_routes} == {
        "dense_linalg.desktop_workspace_entry",
        "dense_linalg.task_scheduler_entry",
        "dense_linalg.project_space_entry",
    }
    assert {item.workflow_id for item in workflow_contracts} == {
        "decomposition_and_solver_strategy_configuration"
    }
    assert {item.task_id for item in task_sheet_entries} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.loading.001",
    }
    assert dense_linalg_capability_contracts_for_workflow_lane("  ") == ()
    assert dense_linalg_capability_contracts_for_shared_foundation_dependency(" ") == ()
    assert dense_linalg_shared_writeback_items_for_workflow_lane("  ") == ()
    assert dense_linalg_shared_writeback_items_for_shared_foundation_area(" ") == ()


def test_dense_linalg_task_sheet_projection_helpers() -> None:
    public_tasks = dense_linalg_public_task_sheet()
    modeling_tasks = dense_linalg_task_sheet_for_workflow_lane(
        "matrix_tensor_object_modeling"
    )
    strategy_tasks = dense_linalg_task_sheet_for_workflow_lane(
        "decomposition_and_solver_strategy_configuration"
    )
    loading_lane_tasks = dense_linalg_task_sheet_for_workflow_lane(
        "dense_sparse_preparation_loading"
    )
    researcher_tasks = dense_linalg_task_sheet_for_role(
        "linear_algebra_application_researcher"
    )
    engineer_tasks = dense_linalg_task_sheet_for_role(
        "linear_algebra_domain_algorithm_engineer"
    )
    solve_tasks = dense_linalg_task_sheet_for_operation("solve")
    qr_tasks = dense_linalg_task_sheet_for_operation(" QR ")

    assert {item.task_id for item in public_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
        "task.dense_linalg.loading.001",
    }
    assert all(item.status == "public" for item in public_tasks)
    assert {item.task_id for item in modeling_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
    }
    assert {item.task_id for item in strategy_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
        "task.dense_linalg.loading.001",
    }
    assert {item.task_id for item in loading_lane_tasks} == {
        "task.dense_linalg.loading.001"
    }
    assert {item.task_id for item in researcher_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.loading.001",
    }
    assert {item.task_id for item in engineer_tasks} == {
        "task.dense_linalg.research.001"
    }
    assert {item.task_id for item in solve_tasks} == {
        "task.dense_linalg.loading.001"
    }
    assert {item.task_id for item in qr_tasks} == {
        "task.dense_linalg.research.001"
    }
    assert linalg.dense_linalg_public_task_sheet() == public_tasks
    assert linalg.dense_linalg_task_sheet_for_workflow_lane(
        "matrix_tensor_object_modeling"
    ) == modeling_tasks
    assert linalg.dense_linalg_task_sheet_for_role(
        "linear_algebra_application_researcher"
    ) == researcher_tasks
    assert linalg.dense_linalg_task_sheet_for_operation("solve") == solve_tasks
    assert dense_linalg_public_task_sheet() == foundation_module.dense_linalg_public_task_sheet()
    assert dense_linalg_task_sheet_for_workflow_lane("  ") == ()
    assert dense_linalg_task_sheet_for_role("  ") == ()
    assert dense_linalg_task_sheet_for_operation("  ") == ()
    assert dense_linalg_task_sheet_for_operation("missing.operation") == ()


def test_dense_linalg_workflow_contract_projection_helpers() -> None:
    workflow_contracts = dense_linalg_workflow_contracts()
    workflow_ids = dense_linalg_workflow_ids()
    result_package_id = "linear_algebra_result_object_package/result_object_pack"
    cache_package_id = "decomposition_workspace_cache_package/workspace_cache_pack"
    solve_entrypoint = "solve"
    strategy_workflow_id = "decomposition_and_solver_strategy_configuration"
    loading_workflow_id = "dense_sparse_preparation_loading"
    modeling_workflow_id = "matrix_tensor_object_modeling"

    strategy_contract = dense_linalg_workflow_contract(strategy_workflow_id)
    loading_contract = dense_linalg_workflow_contract(loading_workflow_id)
    modeling_contract = dense_linalg_workflow_contract(modeling_workflow_id)
    result_output_contracts = dense_linalg_workflow_contracts_for_output(result_package_id)
    cache_output_contracts = dense_linalg_workflow_contracts_for_output(cache_package_id)
    solve_entrypoint_contracts = dense_linalg_workflow_contracts_for_entrypoint(
        solve_entrypoint
    )

    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    rhs = np.array([9.0, 8.0], dtype=np.float64)
    result = np.linalg.solve(matrix, rhs)

    strategy_bundle = dense_linalg_strategy_workflow_bundle(
        "solve",
        matrix,
        result=result,
        rhs=rhs,
        sample_id="workflow.strategy.contract",
    )
    generic_strategy_bundle = dense_linalg_workflow_bundle(
        strategy_workflow_id,
        "solve",
        matrix,
        result=result,
        rhs=rhs,
        sample_id="workflow.strategy.contract",
    )
    loading_bundle = dense_linalg_loading_workflow_bundle(
        "solve",
        matrix,
        result=result,
        rhs=rhs,
    )
    generic_loading_bundle = dense_linalg_workflow_bundle(
        loading_workflow_id,
        "solve",
        matrix,
        result=result,
        rhs=rhs,
        sample_id=f"{loading_workflow_id}.solve",
    )
    modeling_bundle = dense_linalg_modeling_workflow_bundle(
        "solve",
        matrix,
        result=result,
        rhs=rhs,
    )
    generic_modeling_bundle = dense_linalg_workflow_bundle(
        modeling_workflow_id,
        "solve",
        matrix,
        result=result,
        rhs=rhs,
        sample_id=f"{modeling_workflow_id}.solve",
    )

    assert workflow_contracts == foundation_module.dense_linalg_workflow_contracts()
    assert workflow_ids == tuple(item.workflow_id for item in workflow_contracts)
    assert workflow_ids == foundation_module.dense_linalg_workflow_ids()
    assert strategy_contract == foundation_module.dense_linalg_workflow_contract(
        strategy_workflow_id
    )
    assert loading_contract == foundation_module.dense_linalg_workflow_contract(
        loading_workflow_id
    )
    assert modeling_contract == foundation_module.dense_linalg_workflow_contract(
        modeling_workflow_id
    )
    assert strategy_contract == next(
        item for item in workflow_contracts if item.workflow_id == strategy_workflow_id
    )
    assert loading_contract == next(
        item for item in workflow_contracts if item.workflow_id == loading_workflow_id
    )
    assert modeling_contract == next(
        item for item in workflow_contracts if item.workflow_id == modeling_workflow_id
    )
    assert tuple(item.workflow_id for item in result_output_contracts) == tuple(
        item.workflow_id
        for item in workflow_contracts
        if result_package_id in item.outputs
    )
    assert result_output_contracts == foundation_module.dense_linalg_workflow_contracts_for_output(
        result_package_id
    )
    assert tuple(item.workflow_id for item in cache_output_contracts) == tuple(
        item.workflow_id
        for item in workflow_contracts
        if cache_package_id in item.outputs
    )
    assert cache_output_contracts == foundation_module.dense_linalg_workflow_contracts_for_output(
        cache_package_id
    )
    assert tuple(item.workflow_id for item in solve_entrypoint_contracts) == tuple(
        item.workflow_id
        for item in workflow_contracts
        if solve_entrypoint in item.entrypoints
    )
    assert solve_entrypoint_contracts == foundation_module.dense_linalg_workflow_contracts_for_entrypoint(
        solve_entrypoint
    )
    assert linalg.dense_linalg_workflow_ids() == workflow_ids
    assert linalg.dense_linalg_workflow_contracts_for_output(
        result_package_id
    ) == result_output_contracts
    assert linalg.dense_linalg_workflow_contracts_for_entrypoint(
        solve_entrypoint
    ) == solve_entrypoint_contracts
    assert strategy_bundle == generic_strategy_bundle
    assert strategy_bundle == linalg.dense_linalg_workflow_bundle(
        strategy_workflow_id,
        "solve",
        matrix,
        result=result,
        rhs=rhs,
        sample_id="workflow.strategy.contract",
    )
    assert strategy_bundle.workflow_id == strategy_workflow_id
    assert strategy_bundle.sample_id == "workflow.strategy.contract"
    assert loading_bundle == generic_loading_bundle
    assert loading_bundle.sample_id == f"{loading_workflow_id}.solve"
    assert modeling_bundle == generic_modeling_bundle
    assert modeling_bundle.sample_id == f"{modeling_workflow_id}.solve"
    assert dense_linalg_workflow_contract("missing.workflow") is None
    assert dense_linalg_workflow_contracts_for_output("missing.package") == ()
    assert dense_linalg_workflow_contracts_for_output(" ") == ()
    assert dense_linalg_workflow_contracts_for_entrypoint("missing.entrypoint") == ()
    assert dense_linalg_workflow_contracts_for_entrypoint(" ") == ()


def test_dense_linalg_foundation_module_exports_workflow_projection_helpers() -> None:
    expected_exports = {
        "hala_dense_linalg_workflow_contracts_for_output",
        "dense_linalg_workflow_contracts_for_output",
        "hala_dense_linalg_workflow_contracts_for_entrypoint",
        "dense_linalg_workflow_contracts_for_entrypoint",
    }
    result_package_id = "linear_algebra_result_object_package/result_object_pack"
    strategy_entrypoint = "dense_linalg_workspace_entry"

    assert expected_exports.issubset(set(foundation_module.__all__))

    output_contracts = foundation_module.dense_linalg_workflow_contracts_for_output(
        result_package_id
    )
    entrypoint_contracts = foundation_module.dense_linalg_workflow_contracts_for_entrypoint(
        strategy_entrypoint
    )

    assert (
        foundation_module.hala_dense_linalg_workflow_contracts_for_output(result_package_id)
        == output_contracts
    )
    assert (
        foundation_module.hala_dense_linalg_workflow_contracts_for_entrypoint(strategy_entrypoint)
        == entrypoint_contracts
    )
    assert {item.workflow_id for item in output_contracts} == {
        "matrix_tensor_object_modeling",
        "decomposition_and_solver_strategy_configuration"
    }
    assert {item.workflow_id for item in entrypoint_contracts} == {
        "decomposition_and_solver_strategy_configuration"
    }
    assert foundation_module.hala_dense_linalg_workflow_contracts_for_output("missing.package") == ()
    assert foundation_module.hala_dense_linalg_workflow_contracts_for_entrypoint(
        "missing.entrypoint"
    ) == ()


def test_dense_linalg_foundation_module_exports_task_sheet_projection_helpers() -> None:
    expected_exports = {
        "hala_dense_linalg_public_task_sheet",
        "dense_linalg_public_task_sheet",
        "hala_dense_linalg_task_sheet_for_operation",
        "dense_linalg_task_sheet_for_operation",
        "hala_dense_linalg_task_sheet_for_role",
        "dense_linalg_task_sheet_for_role",
        "hala_dense_linalg_task_sheet_for_workflow_lane",
        "dense_linalg_task_sheet_for_workflow_lane",
    }
    workflow_lane = "decomposition_and_solver_strategy_configuration"
    primary_role = "linear_algebra_application_researcher"
    operation = "solve"

    assert expected_exports.issubset(set(foundation_module.__all__))

    public_tasks = foundation_module.dense_linalg_public_task_sheet()
    lane_tasks = foundation_module.dense_linalg_task_sheet_for_workflow_lane(
        workflow_lane
    )
    role_tasks = foundation_module.dense_linalg_task_sheet_for_role(primary_role)
    operation_tasks = foundation_module.dense_linalg_task_sheet_for_operation(operation)

    assert foundation_module.hala_dense_linalg_public_task_sheet() == public_tasks
    assert (
        foundation_module.hala_dense_linalg_task_sheet_for_workflow_lane(
            workflow_lane
        )
        == lane_tasks
    )
    assert (
        foundation_module.hala_dense_linalg_task_sheet_for_role(primary_role)
        == role_tasks
    )
    assert (
        foundation_module.hala_dense_linalg_task_sheet_for_operation(operation)
        == operation_tasks
    )
    assert {item.task_id for item in public_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
        "task.dense_linalg.loading.001",
    }
    assert {item.task_id for item in lane_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
        "task.dense_linalg.loading.001",
    }
    assert {item.task_id for item in role_tasks} == {
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.loading.001",
    }
    assert {item.task_id for item in operation_tasks} == {
        "task.dense_linalg.loading.001"
    }
    assert foundation_module.hala_dense_linalg_task_sheet_for_workflow_lane(
        "missing.workflow"
    ) == ()
    assert foundation_module.hala_dense_linalg_task_sheet_for_role(
        "missing.role"
    ) == ()
    assert foundation_module.hala_dense_linalg_task_sheet_for_operation(
        "missing.operation"
    ) == ()


def test_dense_linalg_workspace_route_payload_projection_helpers() -> None:
    workspace_entry = dense_linalg_workspace_entry()
    sample_id = workspace_entry.regression_sample_ids[0]
    sample = dense_linalg_regression_sample(sample_id)
    result_package_id = "linear_algebra_result_object_package/result_object_pack"
    cache_package_id = "decomposition_workspace_cache_package/workspace_cache_pack"
    sample_package_id = "sparse_tensor_regression_example_package/dense_linalg_sample_pack"
    desktop_target = "unified_desktop_shell_workspace"
    scheduler_target = "unified_task_scheduler"
    project_target = "unified_project_engineering_space"

    assert sample is not None

    formal_object_records = sample.result_object_pack.formal_object_records()
    assert tuple(item["artifact_kind"] for item in formal_object_records) == (
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert (
        sample.result_object_pack.formal_object_record("matrix_property_archive")
        == sample.result_object_pack.formal_object_record_map()["matrix_property_archive"]
    )
    assert sample.result_object_pack.formal_object_record("missing.object") is None
    assert tuple(sample.result_object_pack.package_record_map()) == (result_package_id,)
    assert (
        sample.result_object_pack.package_record(result_package_id)["payload"]["asset_path"]
        == sample.result_object_pack.asset_path
    )
    assert sample.result_object_pack.package_record("missing.package") is None
    assert tuple(sample.result_object_pack.route_payload_map()) == (
        "dense_linalg.desktop_workspace_entry",
    )
    assert sample.result_object_pack.route_payload("missing.route") is None
    assert (
        sample.result_object_pack.route_payload_for_target(desktop_target)["record"]["payload"][
            "asset_path"
        ]
        == sample.result_object_pack.asset_path
    )
    assert sample.result_object_pack.route_payload_for_target(scheduler_target) is None
    assert sample.result_object_pack.route_payload_for_package("missing.package") is None
    assert tuple(item["route_id"] for item in sample.result_object_pack.route_payloads()) == (
        "dense_linalg.desktop_workspace_entry",
    )
    assert tuple(sample.cache_pack.package_record_map()) == (cache_package_id,)
    assert (
        sample.cache_pack.package_record(cache_package_id)["payload"]["asset_path"]
        == sample.cache_pack.asset_path
    )
    assert sample.cache_pack.package_record("missing.package") is None
    assert tuple(sample.cache_pack.route_payload_map()) == ("dense_linalg.task_scheduler_entry",)
    assert sample.cache_pack.route_payload("missing.route") is None
    assert (
        sample.cache_pack.route_payload_for_target(scheduler_target)["record"]["payload"][
            "asset_path"
        ]
        == sample.cache_pack.asset_path
    )
    assert sample.cache_pack.route_payload_for_target(desktop_target) is None
    assert sample.cache_pack.route_payload_for_package("missing.package") is None
    assert tuple(item["route_id"] for item in sample.cache_pack.route_payloads()) == (
        "dense_linalg.task_scheduler_entry",
    )
    assert (
        sample.formal_object_record("matrix_property_archive")
        == sample.formal_object_record_map()["matrix_property_archive"]
    )
    assert sample.formal_object_record("missing.object") is None

    package_records = sample.package_record_map()
    assert tuple(package_records) == workspace_entry.supported_package_kinds
    assert (
        sample.package_record(result_package_id)["payload"]["asset_path"]
        == sample.result_object_pack.asset_path
    )
    assert (
        sample.package_record(cache_package_id)["payload"]["asset_path"]
        == sample.cache_pack.asset_path
    )
    assert (
        sample.package_record(sample_package_id)["payload"]["asset_path"]
        == sample.asset_path
    )
    assert sample.package_record("missing.package") is None

    entry_formal_records = workspace_entry.formal_object_record_map_for_sample(sample_id)
    assert (
        workspace_entry.formal_object_record_for_sample(sample_id, "layout_descriptor")
        == entry_formal_records["layout_descriptor"]
    )
    assert workspace_entry.formal_object_record_for_sample(sample_id, "missing.object") is None
    assert (
        workspace_entry.formal_object_record_for_sample("missing.sample", "layout_descriptor")
        is None
    )

    entry_package_records = workspace_entry.package_record_map_for_sample(sample_id)
    assert tuple(entry_package_records) == workspace_entry.supported_package_kinds
    assert (
        workspace_entry.package_record_for_sample(sample_id, result_package_id)
        == entry_package_records[result_package_id]
    )
    assert workspace_entry.package_record_for_sample(sample_id, "missing.package") is None
    assert (
        workspace_entry.package_record_for_sample("missing.sample", result_package_id)
        is None
    )
    assert workspace_entry.package_record_map_for_sample("missing.sample") == {}

    desktop_route_payload = workspace_entry.route_payload_for_sample(
        sample_id,
        "dense_linalg.desktop_workspace_entry",
    )
    assert desktop_route_payload is not None
    assert desktop_route_payload["record"]["payload"]["asset_path"] == sample.result_object_pack.asset_path
    assert workspace_entry.route_payload_for_sample(sample_id, "missing.route") is None
    assert workspace_entry.route_payload_for_sample("missing.sample", "dense_linalg.desktop_workspace_entry") is None

    route_payloads = workspace_entry.route_payloads_for_sample(sample_id)
    assert tuple(item["route_id"] for item in route_payloads) == tuple(
        route.route_id for route in workspace_entry.workspace_routes
    )

    payload_by_route = {item["route_id"]: item for item in route_payloads}
    assert (
        payload_by_route["dense_linalg.desktop_workspace_entry"]["record"]["payload"][
            "asset_path"
        ]
        == sample.result_object_pack.asset_path
    )
    assert (
        payload_by_route["dense_linalg.task_scheduler_entry"]["record"]["payload"][
            "asset_path"
        ]
        == sample.cache_pack.asset_path
    )
    assert (
        payload_by_route["dense_linalg.project_space_entry"]["record"]["payload"][
            "asset_path"
        ]
        == sample.asset_path
    )
    assert (
        workspace_entry.route_payload_for_target(sample_id, desktop_target)
        == payload_by_route["dense_linalg.desktop_workspace_entry"]
    )
    assert (
        workspace_entry.route_payload_for_target(sample_id, scheduler_target)
        == payload_by_route["dense_linalg.task_scheduler_entry"]
    )
    assert (
        workspace_entry.route_payload_for_target(sample_id, project_target)
        == payload_by_route["dense_linalg.project_space_entry"]
    )
    assert workspace_entry.route_payload_for_target(sample_id, "missing.target") is None
    assert workspace_entry.route_payload_for_target("missing.sample", desktop_target) is None
    assert (
        workspace_entry.route_payload_for_package(sample_id, result_package_id)
        == payload_by_route["dense_linalg.desktop_workspace_entry"]
    )
    assert (
        workspace_entry.route_payload_for_package(sample_id, cache_package_id)
        == payload_by_route["dense_linalg.task_scheduler_entry"]
    )
    assert (
        workspace_entry.route_payload_for_package(sample_id, sample_package_id)
        == payload_by_route["dense_linalg.project_space_entry"]
    )
    assert workspace_entry.route_payload_for_package(sample_id, "missing.package") is None
    assert workspace_entry.route_payload_for_package("missing.sample", result_package_id) is None
    assert workspace_entry.route_payloads_for_sample("missing.sample") == ()


def test_dense_linalg_public_projection_helpers_match_foundation_routes() -> None:
    workspace_entry = dense_linalg_workspace_entry()
    sample_id = workspace_entry.regression_sample_ids[0]
    sample = dense_linalg_regression_sample(sample_id)
    desktop_route_id = "dense_linalg.desktop_workspace_entry"
    result_package_id = "linear_algebra_result_object_package/result_object_pack"
    desktop_target = "unified_desktop_shell_workspace"

    sample_formal_object_record = dense_linalg_regression_sample_formal_object_record(
        sample_id,
        "matrix_property_archive",
    )
    sample_formal_object_record_map = dense_linalg_regression_sample_formal_object_record_map(
        sample_id
    )
    sample_formal_object_records = dense_linalg_regression_sample_formal_object_records(sample_id)
    sample_package_record = dense_linalg_regression_sample_package_record(
        sample_id,
        result_package_id,
    )
    sample_package_records = dense_linalg_regression_sample_package_record_map(sample_id)
    sample_ordered_package_records = dense_linalg_regression_sample_package_records(sample_id)
    entry_formal_object_record = dense_linalg_workspace_entry_formal_object_record(
        sample_id,
        "layout_descriptor",
    )
    entry_formal_object_record_map = dense_linalg_workspace_entry_formal_object_record_map(
        sample_id
    )
    entry_formal_object_records = dense_linalg_workspace_entry_formal_object_records(sample_id)
    entry_package_record = dense_linalg_workspace_entry_package_record(
        sample_id,
        result_package_id,
    )
    entry_package_records = dense_linalg_workspace_entry_package_record_map(sample_id)
    entry_ordered_package_records = dense_linalg_workspace_entry_package_records(sample_id)
    workspace_routes = dense_linalg_workspace_routes()
    workspace_route_ids = dense_linalg_workspace_route_ids()
    workspace_route = dense_linalg_workspace_route(desktop_route_id)
    workspace_route_for_target = dense_linalg_workspace_route_for_target(desktop_target)
    workspace_route_for_package = dense_linalg_workspace_route_for_package(result_package_id)
    route_payload = dense_linalg_workspace_route_payload_for_sample(
        sample_id,
        desktop_route_id,
    )
    route_payload_for_target = dense_linalg_workspace_route_payload_for_target(
        sample_id,
        desktop_target,
    )
    route_payload_for_package = dense_linalg_workspace_route_payload_for_package(
        sample_id,
        result_package_id,
    )
    route_payload_map = dense_linalg_workspace_route_payload_map_for_sample(sample_id)
    route_payloads = dense_linalg_workspace_route_payloads_for_sample(sample_id)

    assert sample is not None
    assert sample_formal_object_record == next(
        item
        for item in sample_formal_object_records
        if item["artifact_kind"] == "matrix_property_archive"
    )
    assert sample_formal_object_record == sample_formal_object_record_map["matrix_property_archive"]
    assert sample_formal_object_record_map == foundation_module.dense_linalg_regression_sample_formal_object_record_map(
        sample_id
    )
    assert sample_formal_object_records == foundation_module.dense_linalg_regression_sample_formal_object_records(
        sample_id
    )
    assert sample_formal_object_record == foundation_module.dense_linalg_regression_sample_formal_object_record(
        sample_id,
        "matrix_property_archive",
    )
    assert sample_package_record == sample_package_records[result_package_id]
    assert sample_package_records == foundation_module.dense_linalg_regression_sample_package_record_map(
        sample_id
    )
    assert sample_package_record == foundation_module.dense_linalg_regression_sample_package_record(
        sample_id,
        result_package_id,
    )
    assert tuple(record["payload"]["asset_path"] for record in sample_ordered_package_records) == (
        sample.result_object_pack.asset_path,
        sample.cache_pack.asset_path,
        sample.asset_path,
    )
    assert sample_ordered_package_records == foundation_module.dense_linalg_regression_sample_package_records(
        sample_id
    )
    assert entry_formal_object_record == next(
        item
        for item in entry_formal_object_records
        if item["artifact_kind"] == "layout_descriptor"
    )
    assert entry_formal_object_record == entry_formal_object_record_map["layout_descriptor"]
    assert entry_formal_object_record_map == foundation_module.dense_linalg_workspace_entry_formal_object_record_map(
        sample_id
    )
    assert entry_formal_object_records == foundation_module.dense_linalg_workspace_entry_formal_object_records(
        sample_id
    )
    assert entry_formal_object_record == foundation_module.dense_linalg_workspace_entry_formal_object_record(
        sample_id,
        "layout_descriptor",
    )
    assert entry_package_record == entry_package_records[result_package_id]
    assert entry_package_records == foundation_module.dense_linalg_workspace_entry_package_record_map(
        sample_id
    )
    assert entry_package_record == foundation_module.dense_linalg_workspace_entry_package_record(
        sample_id,
        result_package_id,
    )
    assert tuple(entry_package_records) == workspace_entry.supported_package_kinds
    assert tuple(record["payload"]["asset_path"] for record in entry_ordered_package_records) == (
        sample.result_object_pack.asset_path,
        sample.cache_pack.asset_path,
        sample.asset_path,
    )
    assert entry_ordered_package_records == foundation_module.dense_linalg_workspace_entry_package_records(
        sample_id
    )
    assert workspace_routes == foundation_module.dense_linalg_workspace_routes()
    assert workspace_route_ids == tuple(route.route_id for route in workspace_entry.workspace_routes)
    assert workspace_route_ids == foundation_module.dense_linalg_workspace_route_ids()
    assert workspace_route == workspace_routes[0]
    assert workspace_route.route_id == desktop_route_id
    assert workspace_route.target == desktop_target
    assert workspace_route.package_id == result_package_id
    assert workspace_route == foundation_module.dense_linalg_workspace_route(desktop_route_id)
    assert workspace_route_for_target == workspace_route
    assert workspace_route_for_target == foundation_module.dense_linalg_workspace_route_for_target(
        desktop_target
    )
    assert workspace_route_for_package == workspace_route
    assert workspace_route_for_package == foundation_module.dense_linalg_workspace_route_for_package(
        result_package_id
    )
    assert tuple(route_payload_map) == tuple(route.route_id for route in workspace_entry.workspace_routes)
    assert route_payload == route_payload_map[desktop_route_id]
    assert route_payload == foundation_module.dense_linalg_workspace_route_payload_for_sample(
        sample_id,
        desktop_route_id,
    )
    assert route_payload_for_target == route_payload
    assert route_payload_for_target == foundation_module.dense_linalg_workspace_route_payload_for_target(
        sample_id,
        desktop_target,
    )
    assert route_payload_for_package == route_payload
    assert route_payload_for_package == foundation_module.dense_linalg_workspace_route_payload_for_package(
        sample_id,
        result_package_id,
    )
    assert route_payload_map == foundation_module.dense_linalg_workspace_route_payload_map_for_sample(
        sample_id
    )
    assert route_payloads == foundation_module.dense_linalg_workspace_route_payloads_for_sample(
        sample_id
    )
    assert tuple(route_payload_map.values()) == route_payloads
    assert (
        dense_linalg_regression_sample_formal_object_record("missing.sample", "matrix_property_archive")
        is None
    )
    assert dense_linalg_regression_sample_formal_object_record_map("missing.sample") == {}
    assert dense_linalg_regression_sample_formal_object_record(sample_id, "missing.object") is None
    assert dense_linalg_regression_sample_formal_object_records("missing.sample") == ()
    assert dense_linalg_regression_sample_package_record("missing.sample", result_package_id) is None
    assert dense_linalg_regression_sample_package_record(sample_id, "missing.package") is None
    assert dense_linalg_regression_sample_package_record_map("missing.sample") == {}
    assert dense_linalg_regression_sample_package_records("missing.sample") == ()
    assert dense_linalg_workspace_entry_formal_object_record_map("missing.sample") == {}
    assert dense_linalg_workspace_entry_formal_object_record("missing.sample", "layout_descriptor") is None
    assert dense_linalg_workspace_entry_formal_object_record(sample_id, "missing.object") is None
    assert dense_linalg_workspace_entry_formal_object_records("missing.sample") == ()
    assert dense_linalg_workspace_entry_package_record("missing.sample", result_package_id) is None
    assert dense_linalg_workspace_entry_package_record(sample_id, "missing.package") is None
    assert dense_linalg_workspace_entry_package_record_map("missing.sample") == {}
    assert dense_linalg_workspace_entry_package_records("missing.sample") == ()
    assert dense_linalg_workspace_route("missing.route") is None
    assert dense_linalg_workspace_route_for_target("missing.target") is None
    assert dense_linalg_workspace_route_for_package("missing.package") is None
    assert dense_linalg_workspace_route_payload_for_sample(sample_id, "missing.route") is None
    assert dense_linalg_workspace_route_payload_for_sample("missing.sample", desktop_route_id) is None
    assert dense_linalg_workspace_route_payload_for_target(sample_id, "missing.target") is None
    assert dense_linalg_workspace_route_payload_for_target("missing.sample", desktop_target) is None
    assert dense_linalg_workspace_route_payload_for_package(sample_id, "missing.package") is None
    assert dense_linalg_workspace_route_payload_for_package("missing.sample", result_package_id) is None
    assert dense_linalg_workspace_route_payload_map_for_sample("missing.sample") == {}
    assert dense_linalg_workspace_route_payloads_for_sample("missing.sample") == ()


def test_dense_linalg_native_view_helpers_preserve_fortran_layout() -> None:
    matrix = np.asfortranarray(
        np.array(
            [
                [4.0, 1.0],
                [1.0, 3.0],
            ],
            dtype=np.float64,
        )
    )
    rhs = np.asfortranarray(np.array([[1.0], [2.0]], dtype=np.float64))
    solution = np.linalg.solve(matrix, rhs)

    layout = foundation_module.layout_descriptor(matrix, name="fortran_probe")
    native_layout = foundation_module._native_layout_descriptor(matrix)

    assert layout.dense_descriptor.storage_order.value == "column_major"
    assert layout.dense_descriptor.strides == tuple(int(item) for item in matrix.strides)

    if native_layout is not None:
        assert int(native_layout.layout_kind) == 2
        assert int(native_layout.leading_dimension) == matrix.shape[0]
        assert layout.leading_dimension == int(native_layout.leading_dimension)

    native_budget = foundation_module._native_workspace_budget_table(
        "solve",
        matrix,
        rhs=rhs,
        strategy_code=2,
    )
    if native_budget is not None:
        assert int(native_budget.rows) == matrix.shape[0]
        assert int(native_budget.cols) == matrix.shape[1]
        assert int(native_budget.nrhs) == rhs.shape[1]

    native_validation = foundation_module._native_validation_report(
        "solve",
        matrix,
        solution,
        rhs=rhs,
        expected=None,
    )
    if native_validation is not None:
        report, status = native_validation
        assert status == 0
        assert int(report.input_rows) == matrix.shape[0]
        assert int(report.input_cols) == matrix.shape[1]
        assert int(report.rhs_cols) == rhs.shape[1]


def _assert_runtime_foundation_attachment(
    result: object,
    *,
    operation: str,
    sample_id: str,
) -> None:
    assert getattr(result, "dense_linalg_runtime_sample_id") == sample_id
    assert getattr(result, "dense_linalg_result_object_pack").operation == operation
    assert getattr(result, "dense_linalg_workspace_cache_pack").operation == operation
    assert (
        getattr(result, "dense_linalg_modeling_workflow_bundle").workflow_id
        == "matrix_tensor_object_modeling"
    )
    assert (
        getattr(result, "dense_linalg_loading_workflow_bundle").workflow_id
        == "dense_sparse_preparation_loading"
    )
    assert (
        getattr(result, "dense_linalg_strategy_workflow_bundle").workflow_id
        == "decomposition_and_solver_strategy_configuration"
    )
    assert tuple(
        bundle.workflow_id for bundle in getattr(result, "dense_linalg_workflow_bundles")
    ) == (
        "matrix_tensor_object_modeling",
        "dense_sparse_preparation_loading",
        "decomposition_and_solver_strategy_configuration",
    )
    assert tuple(getattr(result, "dense_linalg_workflow_bundle_map")) == (
        "matrix_tensor_object_modeling",
        "dense_sparse_preparation_loading",
        "decomposition_and_solver_strategy_configuration",
    )
    assert getattr(result, "dense_linalg_result_object_pack").workflow_bindings == (
        "matrix_tensor_object_modeling",
        "decomposition_and_solver_strategy_configuration",
    )
    assert tuple(item["artifact_kind"] for item in getattr(result, "dense_linalg_formal_object_records")) == (
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert tuple(getattr(result, "dense_linalg_package_record_map")) == (
        "linear_algebra_result_object_package/result_object_pack",
        "decomposition_workspace_cache_package/workspace_cache_pack",
    )
    assert tuple(
        record["payload"]["asset_path"] for record in getattr(result, "dense_linalg_package_records")
    ) == (
        getattr(result, "dense_linalg_result_object_pack").asset_path,
        getattr(result, "dense_linalg_workspace_cache_pack").asset_path,
    )
    assert (
        getattr(result, "dense_linalg_result_object_pack").formal_object_record(
            "layout_descriptor"
        )["artifact_kind"]
        == "layout_descriptor"
    )
    assert (
        getattr(result, "dense_linalg_workspace_cache_pack").formal_object_record(
            "workspace_budget_table"
        )["artifact_kind"]
        == "workspace_budget_table"
    )
    assert tuple(
        getattr(result, "dense_linalg_result_object_pack").package_record_map()
    ) == ("linear_algebra_result_object_package/result_object_pack",)
    assert tuple(
        getattr(result, "dense_linalg_workspace_cache_pack").package_record_map()
    ) == ("decomposition_workspace_cache_package/workspace_cache_pack",)
    assert (
        getattr(result, "dense_linalg_result_object_pack").route_payload_for_target(
            "unified_desktop_shell_workspace"
        )["record"]["payload"]["asset_path"]
        == getattr(result, "dense_linalg_result_object_pack").asset_path
    )
    assert (
        getattr(result, "dense_linalg_workspace_cache_pack").route_payload_for_target(
            "unified_task_scheduler"
        )["record"]["payload"]["asset_path"]
        == getattr(result, "dense_linalg_workspace_cache_pack").asset_path
    )
    assert (
        getattr(result, "dense_linalg_result_object_pack").route_payload_for_target(
            "unified_task_scheduler"
        )
        is None
    )
    assert (
        getattr(result, "dense_linalg_workspace_cache_pack").route_payload_for_target(
            "unified_desktop_shell_workspace"
        )
        is None
    )
    assert getattr(result, "dense_linalg_result_object_pack").result_validation_report.passed is True
    assert (
        getattr(result, "dense_linalg_strategy_workflow_bundle").result_object_pack.asset_path
        == getattr(result, "dense_linalg_result_object_pack").asset_path
    )


def test_dense_linalg_runtime_solve_results_attach_foundation_packets() -> None:
    runtime_results = (
        (
            "lu",
            "runtime.lu.2x2.rhs0.float64",
            linalg.lu(np.array([[4.0, 3.0], [6.0, 3.0]], dtype=np.float64), return_result=True),
        ),
        (
            "qr",
            "runtime.qr.3x2.rhs0.float64",
            linalg.qr(
                np.array(
                    [
                        [1.0, 2.0],
                        [3.0, 4.0],
                        [5.0, 6.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "cholesky",
            "runtime.cholesky.2x2.rhs0.float64",
            linalg.cholesky(
                np.array(
                    [
                        [4.0, 1.0],
                        [1.0, 3.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "ldl",
            "runtime.ldl.3x3.rhs0.float64",
            linalg.ldl(
                np.array(
                    [
                        [4.0, 2.0, 2.0],
                        [2.0, 2.0, 0.0],
                        [2.0, 0.0, -3.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "svd",
            "runtime.svd.3x2.rhs0.float64",
            linalg.svd(
                np.array(
                    [
                        [1.0, 0.0],
                        [0.0, 2.0],
                        [3.0, 4.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "eig",
            "runtime.eig.2x2.rhs0.float64",
            linalg.eig(
                np.array(
                    [
                        [0.0, 1.0],
                        [-2.0, -3.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "eigh",
            "runtime.eigh.2x2.rhs0.float64",
            linalg.eigh(
                np.array(
                    [
                        [2.0, 1.0],
                        [1.0, 2.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "expm",
            "runtime.expm.2x2.rhs0.float64",
            linalg.expm(
                np.array(
                    [
                        [1.0, 0.0],
                        [0.0, 2.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "logm",
            "runtime.logm.2x2.rhs0.float64",
            linalg.logm(
                np.array(
                    [
                        [2.0, 0.0],
                        [0.0, 3.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "sqrtm",
            "runtime.sqrtm.2x2.rhs0.float64",
            linalg.sqrtm(
                np.array(
                    [
                        [4.0, 0.0],
                        [0.0, 9.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "powm",
            "runtime.powm.2x2.rhs0.float64.power1_5",
            linalg.powm(
                np.array(
                    [
                        [4.0, 0.0],
                        [0.0, 9.0],
                    ],
                    dtype=np.float64,
                ),
                1.5,
                return_result=True,
            ),
        ),
        (
            "sinm",
            "runtime.sinm.2x2.rhs0.float64",
            linalg.sinm(
                np.array(
                    [
                        [0.0, 1.0],
                        [-1.0, 0.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
        (
            "cosm",
            "runtime.cosm.2x2.rhs0.float64",
            linalg.cosm(
                np.array(
                    [
                        [0.0, 1.0],
                        [-1.0, 0.0],
                    ],
                    dtype=np.float64,
                ),
                return_result=True,
            ),
        ),
    )
    for operation, sample_id, result in runtime_results:
        _assert_runtime_foundation_attachment(
            result,
            operation=operation,
            sample_id=sample_id,
        )

    solve_matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    solve_rhs = np.array([9.0, 8.0], dtype=np.float64)
    solve_result = linalg.solve(solve_matrix, solve_rhs, return_result=True)

    _assert_runtime_foundation_attachment(
        solve_result,
        operation="solve",
        sample_id="runtime.solve.2x2.rhs1.float64",
    )
    assert solve_result.dense_linalg_result_object_pack.primary_result_name == "solution"

    manual_solve_pack = foundation_module.dense_linalg_result_object_pack(
        "solve",
        solve_matrix,
        solve_result,
        rhs=solve_rhs,
        sample_id="manual.solve",
    )
    assert manual_solve_pack.sample_id == "manual.solve"
    assert manual_solve_pack.result_validation_report.passed is True
    manual_solve_cache_pack = foundation_module.dense_linalg_workspace_cache_pack(
        "solve",
        solve_matrix,
        solve_result,
        rhs=solve_rhs,
        sample_id="manual.solve.cache",
    )
    assert manual_solve_cache_pack.sample_id == "manual.solve.cache"
    assert manual_solve_cache_pack.result_validation_report.passed is True

    lstsq_matrix = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=np.float64)
    lstsq_rhs = np.array([1.0, 2.0, 3.0], dtype=np.float64)
    lstsq_result = linalg.lstsq(lstsq_matrix, lstsq_rhs, return_result=True)

    _assert_runtime_foundation_attachment(
        lstsq_result,
        operation="lstsq",
        sample_id="runtime.lstsq.3x2.rhs1.float64",
    )
    assert lstsq_result.dense_linalg_result_object_pack.primary_result_shape == (2,)
    manual_lstsq_pack = foundation_module.dense_linalg_result_object_pack(
        "lstsq",
        lstsq_matrix,
        lstsq_result,
        rhs=lstsq_rhs,
        sample_id="manual.lstsq.result",
    )
    assert manual_lstsq_pack.sample_id == "manual.lstsq.result"
    assert manual_lstsq_pack.result_validation_report.passed is True

    manual_lstsq_cache_pack = foundation_module.dense_linalg_workspace_cache_pack(
        "lstsq",
        lstsq_matrix,
        lstsq_result,
        rhs=lstsq_rhs,
        sample_id="manual.lstsq",
    )
    assert manual_lstsq_cache_pack.sample_id == "manual.lstsq"
    assert manual_lstsq_cache_pack.result_validation_report.passed is True


def test_dense_linalg_internal_execute_public_operation_preserves_solver_result_objects() -> None:
    solve_matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    solve_rhs = np.array([9.0, 8.0], dtype=np.float64)
    solve_result = foundation_module._execute_public_operation("solve", solve_matrix, solve_rhs)

    _assert_runtime_foundation_attachment(
        solve_result,
        operation="solve",
        sample_id="runtime.solve.2x2.rhs1.float64",
    )
    assert np.allclose(np.asarray(solve_result.solution), np.linalg.solve(solve_matrix, solve_rhs))

    lstsq_matrix = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=np.float64)
    lstsq_rhs = np.array([1.0, 2.0, 3.0], dtype=np.float64)
    lstsq_result = foundation_module._execute_public_operation("lstsq", lstsq_matrix, lstsq_rhs)

    _assert_runtime_foundation_attachment(
        lstsq_result,
        operation="lstsq",
        sample_id="runtime.lstsq.3x2.rhs1.float64",
    )
    expected_solution, _, _, _ = np.linalg.lstsq(lstsq_matrix, lstsq_rhs, rcond=None)
    assert np.allclose(np.asarray(lstsq_result.solution), expected_solution)


def test_dense_linalg_native_validation_accepts_solver_result_objects() -> None:
    solve_matrix = np.asfortranarray(np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64))
    solve_rhs = np.asfortranarray(np.array([[9.0], [8.0]], dtype=np.float64))
    solve_result = linalg.solve(solve_matrix, solve_rhs, return_result=True)
    solve_validation = foundation_module._native_validation_report(
        "solve",
        solve_matrix,
        solve_result,
        rhs=solve_rhs,
        expected=None,
    )
    if solve_validation is not None:
        report, status = solve_validation
        assert status == 0
        assert int(report.input_rows) == solve_matrix.shape[0]
        assert int(report.input_cols) == solve_matrix.shape[1]
        assert int(report.rhs_cols) == solve_rhs.shape[1]

    lstsq_matrix = np.asfortranarray(
        np.array(
            [
                [1.0, 1.0],
                [1.0, 2.0],
                [1.0, 3.0],
            ],
            dtype=np.float64,
        )
    )
    lstsq_rhs = np.asfortranarray(np.array([[1.0], [2.0], [3.0]], dtype=np.float64))
    lstsq_result = linalg.lstsq(lstsq_matrix, lstsq_rhs, return_result=True)
    lstsq_validation = foundation_module._native_validation_report(
        "lstsq",
        lstsq_matrix,
        lstsq_result,
        rhs=lstsq_rhs,
        expected=None,
    )
    if lstsq_validation is not None:
        report, status = lstsq_validation
        assert status == 0
        assert int(report.input_rows) == lstsq_matrix.shape[0]
        assert int(report.input_cols) == lstsq_matrix.shape[1]
        assert int(report.rhs_cols) == lstsq_rhs.shape[1]
