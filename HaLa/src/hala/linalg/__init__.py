"""Compatibility linear algebra facade.

Dense linear algebra is standardized on ``hala.linalg`` and re-exported by
``hala.numeric`` for compatibility.
Sparse linear algebra is standardized on ``hala.sparse``.
Tensor routines remain here because they do not have a newer replacement yet.
"""

from __future__ import annotations

import ctypes as _ctypes
from dataclasses import dataclass
from pathlib import Path
import sys as _sys
from typing import Any

import numpy as np

from hala.core.results import (
    CholeskyFactorizationResult,
    DirectSolveResult,
    EigenSolveResult,
    LUFactorizationResult,
    LeastSquaresResult,
    MatrixFunctionEvidence,
    MatrixFunctionResult,
    QRFactorizationResult,
    TruncatedSVDResult,
    build_direct_solve_result,
    build_eigen_solve_result,
    build_least_squares_result,
    build_matrix_function_result,
    dense_array_diagnostics,
    merge_diagnostics,
)
from hala.numeric.algorithms.linalg_core import (
    determinant as _legacy_determinant,
    inverse_iteration as _legacy_inverse_iteration,
    lu_decomposition as _legacy_lu_decomposition,
    matrix_inverse as _legacy_matrix_inverse,
    qr_algorithm as _legacy_qr_algorithm,
    qr_algorithm_full as _legacy_qr_algorithm_full,
    solve_lu as _legacy_solve_lu,
    svd_jacobi as _legacy_svd_jacobi,
)
from hala.numeric.matrix import Matrix, array, diag, eye, ones, rand, randn, zeros
from hala.sparse import (
    CSCMatrix,
    COOMatrix,
    CSRMatrix,
    DIAMatrix,
    DOKMatrix,
    LILMatrix,
    SparseMatrix,
    bicgstab,
    cg,
    density,
    eigs,
    eigsh,
    estimate_bandwidth,
    gmres,
    graph_laplacian,
    issymmetric,
    kron as _sparse_kron,
    nnz,
    sparse,
    speye,
    spchol,
    spdiags,
    splu,
    sprand,
    sprandn,
    spsolve,
    spsolve_triangular,
    spzeros,
    spy,
    svds,
)

from ._abi import (
    DENSE_LINALG_BRIDGE_ENTRYPOINT,
    HALA_EIG_NATIVE_CONTRACT,
    HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS,
    HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS,
    HALA_QR_NATIVE_CONTRACT,
    _HALA_BOOL,
    _HALA_C128,
    _HALA_C64,
    _HALA_F32,
    _HALA_F64,
    _HALA_I32,
    _HALA_I64,
    _HALA_U8,
    _numpy_to_hala_dtype,
    expected_native_qr_shapes,
    is_real_symmetric_matrix,
    load_dense_linalg_bridge,
)
from .foundation import (
    DENSE_LINALG_FOUNDATION_PACKET,
    DENSE_LINALG_FOUNDATION_STAGE,
    DENSE_LINALG_FOUNDATION_VERSION,
    DenseAcceptanceCase,
    DenseLinalgAcceptanceEvaluation,
    DenseLinalgAcceptanceGate,
    DenseLinalgAcceptanceReport,
    DenseLinalgCapabilityContract,
    DenseLinalgCommitmentLevel,
    DenseLinalgExternalBridgePlan,
    DenseLinalgExternalBridgePolicy,
    DenseLinalgFoundationAssetStatus,
    DenseLinalgFoundationFreezeChecklist,
    DenseLinalgFoundationReadiness,
    DenseLinalgFoundationStatusSummary,
    DenseLayoutDescriptor,
    DenseLinalgFoundationPacket,
    DenseLinalgFormalObject,
    DenseLinalgGateDimension,
    DenseLinalgGateEvaluation,
    DenseLinalgRegressionSamplePack,
    DenseLinalgResultObjectPack,
    DenseLinalgSharedWritebackItem,
    DenseLinalgStageDeliverable,
    DenseLinalgTaskSheetEntry,
    DenseLinalgTemplateAsset,
    DenseLinalgWorkflowBundle,
    DenseLinalgWorkflowContract,
    DenseLinalgWorkspaceCachePack,
    DenseLinalgWorkspaceEntry,
    DenseLinalgWorkspaceRoute,
    DenseMatrixPropertyArchive,
    DenseResultValidationReport,
    DenseValidationMode,
    DenseWorkspaceBudgetEntry,
    DenseWorkspaceBudgetTable,
    DenseWorkspaceStrategy,
    dense_linalg_acceptance_case,
    dense_linalg_acceptance_case_result,
    dense_linalg_acceptance_case_results,
    dense_linalg_acceptance_case_ids,
    dense_linalg_acceptance_cases,
    dense_linalg_acceptance_gate,
    dense_linalg_acceptance_gates,
    dense_linalg_acceptance_report,
    dense_linalg_acceptance_suite,
    dense_linalg_asset,
    dense_linalg_asset_names,
    dense_linalg_assets,
    dense_linalg_asset_paths,
    dense_linalg_foundation_asset_status,
    dense_linalg_foundation_asset_statuses,
    dense_linalg_build_regression_sample_pack,
    dense_linalg_capability_contract,
    dense_linalg_capability_contract_ids,
    dense_linalg_capability_contracts_for_promotion_stage,
    dense_linalg_capability_contracts_for_shared_foundation_dependency,
    dense_linalg_capability_contracts_for_workflow_lane,
    dense_linalg_capability_contracts,
    dense_linalg_external_bridge_ids,
    dense_linalg_external_bridge_policies,
    dense_linalg_external_bridge_policy,
    dense_linalg_external_bridge_plan,
    dense_linalg_external_bridge_plans,
    dense_linalg_external_bridge_plans_for_replacement_stage,
    dense_linalg_external_bridge_plans_for_scope,
    dense_linalg_formal_object,
    dense_linalg_formal_object_ids,
    dense_linalg_formal_objects_for_workflow_lane,
    dense_linalg_foundation_blocking_items,
    dense_linalg_foundation_freeze_checklist,
    dense_linalg_foundation_freeze_checklist_for_workflow,
    dense_linalg_foundation_gate_status,
    dense_linalg_foundation_promotion_ready,
    dense_linalg_foundation_readiness,
    dense_linalg_foundation_status_summary,
    dense_linalg_foundation_packet,
    dense_linalg_frozen_object_ids,
    dense_linalg_formal_objects,
    dense_linalg_hardware_evaluation_lanes,
    dense_linalg_integration_targets,
    dense_linalg_internal_validation_capability_ids,
    dense_linalg_internal_validation_capability_contracts,
    dense_linalg_internal_validation_capabilities,
    dense_linalg_loading_workflow_bundle,
    dense_linalg_public_capability_contracts,
    dense_linalg_public_capability_ids,
    dense_linalg_public_capabilities,
    dense_linalg_public_regression_samples,
    dense_linalg_reference_profiles,
    dense_linalg_modeling_workflow_bundle,
    dense_linalg_regression_sample_formal_object_record,
    dense_linalg_regression_sample_formal_object_record_map,
    dense_linalg_regression_sample_formal_object_records,
    dense_linalg_regression_sample_package_record,
    dense_linalg_regression_sample_package_record_map,
    dense_linalg_regression_sample_package_records,
    dense_linalg_regression_sample,
    dense_linalg_regression_sample_ids,
    dense_linalg_regression_samples,
    dense_linalg_regression_sample_packs,
    dense_linalg_result_object_pack,
    dense_linalg_runtime_alignment,
    dense_linalg_shared_foundation_alignment,
    dense_linalg_shared_writeback_item,
    dense_linalg_shared_writeback_item_ids,
    dense_linalg_shared_writeback_items,
    dense_linalg_shared_writeback_items_for_shared_foundation_area,
    dense_linalg_shared_writeback_items_for_workflow_lane,
    dense_linalg_stage_deliverable,
    dense_linalg_stage_deliverable_ids,
    dense_linalg_stage_deliverables,
    dense_linalg_strategy_workflow_bundle,
    dense_linalg_task,
    dense_linalg_task_ids,
    dense_linalg_public_task_sheet,
    dense_linalg_task_sheet,
    dense_linalg_task_sheet_for_operation,
    dense_linalg_task_sheet_for_required_output,
    dense_linalg_task_sheet_for_role,
    dense_linalg_task_sheet_for_workflow_lane,
    dense_linalg_template_asset,
    dense_linalg_template_asset_ids,
    dense_linalg_template_assets,
    dense_linalg_workflow_contract,
    dense_linalg_workflow_contracts_for_entrypoint,
    dense_linalg_workflow_contracts_for_formal_object,
    dense_linalg_workflow_contracts_for_output,
    dense_linalg_workflow_bundle,
    dense_linalg_workflow_contracts,
    dense_linalg_workflow_ids,
    dense_linalg_whole_machine_entry_capability_contracts,
    dense_linalg_workspace_cache_pack,
    dense_linalg_workspace_entry,
    dense_linalg_workspace_entry_formal_object_record,
    dense_linalg_workspace_entry_formal_object_record_map,
    dense_linalg_workspace_entry_formal_object_records,
    dense_linalg_workspace_entry_package_record,
    dense_linalg_workspace_entry_package_record_map,
    dense_linalg_workspace_entry_package_records,
    dense_linalg_workspace_route_ids,
    dense_linalg_workspace_route,
    dense_linalg_workspace_route_for_package,
    dense_linalg_workspace_route_payload_for_package,
    dense_linalg_workspace_route_payload_for_sample,
    dense_linalg_workspace_route_payload_for_target,
    dense_linalg_workspace_route_payload_map_for_sample,
    dense_linalg_workspace_route_payloads_for_sample,
    dense_linalg_workspace_routes_for_required_object,
    dense_linalg_workspace_route_for_target,
    dense_linalg_workspace_routes,
    hala_dense_linalg_acceptance_case,
    hala_dense_linalg_acceptance_case_result,
    hala_dense_linalg_acceptance_case_results,
    hala_dense_linalg_acceptance_case_ids,
    hala_dense_linalg_acceptance_cases,
    hala_dense_linalg_acceptance_gate,
    hala_dense_linalg_acceptance_gates,
    hala_dense_linalg_acceptance_report,
    hala_dense_linalg_acceptance_suite,
    hala_dense_linalg_asset,
    hala_dense_linalg_asset_names,
    hala_dense_linalg_assets,
    hala_dense_linalg_asset_paths,
    hala_dense_linalg_foundation_asset_status,
    hala_dense_linalg_foundation_asset_statuses,
    hala_dense_linalg_capability_contracts,
    hala_dense_linalg_capability_contract,
    hala_dense_linalg_capability_contract_ids,
    hala_dense_linalg_capability_contracts_for_promotion_stage,
    hala_dense_linalg_capability_contracts_for_shared_foundation_dependency,
    hala_dense_linalg_capability_contracts_for_workflow_lane,
    hala_dense_linalg_external_bridge_ids,
    hala_dense_linalg_external_bridge_policies,
    hala_dense_linalg_external_bridge_policy,
    hala_dense_linalg_external_bridge_plans,
    hala_dense_linalg_external_bridge_plan,
    hala_dense_linalg_external_bridge_plans_for_replacement_stage,
    hala_dense_linalg_external_bridge_plans_for_scope,
    hala_dense_linalg_foundation_blocking_items,
    hala_dense_linalg_foundation_freeze_checklist,
    hala_dense_linalg_foundation_freeze_checklist_for_workflow,
    hala_dense_linalg_foundation_gate_status,
    hala_dense_linalg_foundation_packet,
    hala_dense_linalg_foundation_promotion_ready,
    hala_dense_linalg_foundation_readiness,
    hala_dense_linalg_foundation_status_summary,
    hala_dense_linalg_formal_objects,
    hala_dense_linalg_formal_object,
    hala_dense_linalg_formal_object_ids,
    hala_dense_linalg_formal_objects_for_workflow_lane,
    hala_dense_linalg_frozen_object_ids,
    hala_dense_linalg_hardware_evaluation_lanes,
    hala_dense_linalg_integration_targets,
    hala_dense_linalg_internal_validation_capability_ids,
    hala_dense_linalg_internal_validation_capability_contracts,
    hala_dense_linalg_internal_validation_capabilities,
    hala_dense_linalg_loading_workflow_bundle,
    hala_dense_linalg_modeling_workflow_bundle,
    hala_dense_linalg_public_capability_contracts,
    hala_dense_linalg_public_capability_ids,
    hala_dense_linalg_public_capabilities,
    hala_dense_linalg_public_regression_samples,
    hala_dense_linalg_reference_profiles,
    hala_dense_linalg_regression_sample_formal_object_record,
    hala_dense_linalg_regression_sample_formal_object_record_map,
    hala_dense_linalg_regression_sample_formal_object_records,
    hala_dense_linalg_regression_sample_package_record,
    hala_dense_linalg_regression_sample_package_record_map,
    hala_dense_linalg_regression_sample_package_records,
    hala_dense_linalg_regression_sample,
    hala_dense_linalg_regression_sample_ids,
    hala_dense_linalg_regression_samples,
    hala_dense_linalg_runtime_alignment,
    hala_dense_linalg_shared_foundation_alignment,
    hala_dense_linalg_shared_writeback_items,
    hala_dense_linalg_shared_writeback_item,
    hala_dense_linalg_shared_writeback_item_ids,
    hala_dense_linalg_shared_writeback_items_for_shared_foundation_area,
    hala_dense_linalg_shared_writeback_items_for_workflow_lane,
    hala_dense_linalg_stage_deliverables,
    hala_dense_linalg_stage_deliverable,
    hala_dense_linalg_stage_deliverable_ids,
    hala_dense_linalg_task_sheet,
    hala_dense_linalg_task,
    hala_dense_linalg_task_ids,
    hala_dense_linalg_public_task_sheet,
    hala_dense_linalg_task_sheet_for_operation,
    hala_dense_linalg_task_sheet_for_required_output,
    hala_dense_linalg_task_sheet_for_role,
    hala_dense_linalg_task_sheet_for_workflow_lane,
    hala_dense_linalg_template_assets,
    hala_dense_linalg_template_asset,
    hala_dense_linalg_template_asset_ids,
    hala_dense_linalg_workflow_contracts,
    hala_dense_linalg_workflow_contract,
    hala_dense_linalg_workflow_contracts_for_entrypoint,
    hala_dense_linalg_workflow_contracts_for_formal_object,
    hala_dense_linalg_workflow_contracts_for_output,
    hala_dense_linalg_workflow_ids,
    hala_dense_linalg_workflow_bundle,
    hala_dense_linalg_strategy_workflow_bundle,
    hala_dense_linalg_whole_machine_entry_capability_contracts,
    hala_dense_linalg_workspace_entry,
    hala_dense_linalg_workspace_entry_formal_object_record,
    hala_dense_linalg_workspace_entry_formal_object_record_map,
    hala_dense_linalg_workspace_entry_formal_object_records,
    hala_dense_linalg_workspace_entry_package_record,
    hala_dense_linalg_workspace_entry_package_record_map,
    hala_dense_linalg_workspace_entry_package_records,
    hala_dense_linalg_workspace_route_ids,
    hala_dense_linalg_workspace_routes,
    hala_dense_linalg_workspace_route,
    hala_dense_linalg_workspace_route_for_package,
    hala_dense_linalg_workspace_route_payload_for_package,
    hala_dense_linalg_workspace_route_payload_for_sample,
    hala_dense_linalg_workspace_route_payload_for_target,
    hala_dense_linalg_workspace_route_payload_map_for_sample,
    hala_dense_linalg_workspace_route_payloads_for_sample,
    hala_dense_linalg_workspace_routes_for_required_object,
    hala_dense_linalg_workspace_route_for_target,
    layout_descriptor,
    matrix_property_archive,
    result_validation_report,
    workspace_budget_table,
    _workflow_bundle_from_contract,
    _workflow_contract_map,
)
from . import tensor as _tensor

_HALA_MAX_NDIM = 32

_DENSE_LINALG_SHARED_NATIVE_METHODS = (
    "lu",
    "qr",
    "cholesky",
    "ldl",
    "svd",
    "solve",
    "lstsq",
    "inv",
    "pinv",
    "det",
    "trace",
    "norm",
    "rank",
    "cond",
    "expm",
    "powm",
    "logm",
    "sinm",
    "cosm",
    "sqrtm",
)

_DENSE_LINALG_RUNTIME_VALIDATED_NATIVE_METHODS = (
    "eigh",
)

_DENSE_LINALG_NUMPY_FALLBACK_METHODS = (
    "qr",
    "cholesky",
    "svd",
    "eig",
    "eigh",
    "solve",
    "lstsq",
    "inv",
    "pinv",
    "det",
    "norm",
    "rank",
    "cond",
)

_DENSE_LINALG_RUNTIME_VALIDATED_PATH_KEYS = {
    "eigh": "eigh(symmetric-real)",
}

_DENSE_LINALG_DISABLED_NATIVE_PATHS = {
    "eig(general)": "native general eig remains behind internal validation; the public eig surface falls back to NumPy",
    "eig(complex-input)": "native eig currently accepts real matrices only; complex input falls back to NumPy",
    "eigh(complex-input)": "native eigh currently accepts symmetric real matrices only; complex Hermitian input falls back to NumPy",
}

_DENSE_LINALG_NATIVE_SYMBOLS = {
    "lu": "hala_lu",
    "qr": "hala_qr",
    "cholesky": "hala_cholesky",
    "ldl": "hala_ldl",
    "svd": "hala_svd",
    "eig": "hala_eig",
    "eigh": "hala_eigh",
    "solve": "hala_solve",
    "lstsq": "hala_lstsq",
    "inv": "hala_inv",
    "pinv": "hala_pinv",
    "det": "hala_det",
    "trace": "hala_trace",
    "norm": "hala_norm",
    "rank": "hala_rank",
    "cond": "hala_cond",
    "expm": "hala_expm",
    "powm": "hala_powm",
    "logm": "hala_logm",
    "sinm": "hala_sinm",
    "cosm": "hala_cosm",
    "sqrtm": "hala_sqrtm",
}

_DENSE_LINALG_NATIVE_KERNEL_FILES = (
    "csrc/linalg/lu.cpp",
    "csrc/linalg/qr.cpp",
    "csrc/linalg/cholesky.cpp",
    "csrc/linalg/ldl.cpp",
    "csrc/linalg/svd.cpp",
    "csrc/linalg/eigen.cpp",
    "csrc/linalg/solve.cpp",
    "csrc/linalg/foundation.cpp",
)

_DENSE_NATIVE_BRIDGE_ROUTE = (
    "materialize_noncontiguous_dense_input_to_contiguous_before_hala_array_from_data"
)

_DENSE_NATIVE_BRIDGE_MATERIALIZATION_CONTRACT = {
    "dense_python_to_native_bridge": _DENSE_NATIVE_BRIDGE_ROUTE,
}

_DENSE_NATIVE_BRIDGE_STRIDE_CONTRACT = (
    "dense Python/native bridge guarantees value, shape, and dtype only after contiguous "
    "materialization; it does not preserve original NumPy stride or layout metadata across "
    "hala_array_from_data"
)

_DENSE_NATIVE_BRIDGE_PRIMARY_BLOCKER = {
    "route": _DENSE_NATIVE_BRIDGE_ROUTE,
    "entrypoints": ("hala.linalg._numpy_to_hala", "hala.linalg._abi.native_array_from_numpy"),
    "reason": (
        "hala_array_from_data(...) accepts only a data pointer plus shape/dtype metadata, so the "
        "bridge cannot pass original NumPy stride/layout metadata through to native consumers"
    ),
    "root_cause": "hala_array_from_data(...) is a shape-only ABI",
    "upgrade_path": (
        "extend hala_array_from_data(...) or add a sibling ABI that accepts explicit "
        "strides/layout metadata before promising stride/layout passthrough"
    ),
}


def _runtime_disabled_native_paths():
    disabled = dict(_DENSE_LINALG_DISABLED_NATIVE_PATHS)
    if _get_c_lib() is None:
        disabled["eigh(symmetric-real)"] = (
            "native symmetric eigh is unavailable in the currently loaded bridge build"
        )
        return disabled
    probe = np.array([[2.0, 0.25], [0.25, 1.0]], dtype=np.float64)
    if _native_eig(probe, symmetric=True) is None:
        disabled["eigh(symmetric-real)"] = (
            "native symmetric eigh is unavailable in the currently loaded bridge build"
        )
    return disabled


def _runtime_validated_native_ready_methods(disabled_paths: dict[str, str] | None = None):
    blocked_paths = _runtime_disabled_native_paths() if disabled_paths is None else disabled_paths
    return tuple(
        method
        for method in _DENSE_LINALG_RUNTIME_VALIDATED_NATIVE_METHODS
        if _DENSE_LINALG_RUNTIME_VALIDATED_PATH_KEYS.get(method) not in blocked_paths
    )


def dense_linalg_backend_report():
    """Return the current dense-linalg facade, binding, and fallback contract."""
    package_dir = Path(__file__).resolve().parent
    shadow_module_file = package_dir.parent / "linalg.py"
    lib = _get_c_lib()
    native_loaded = lib is not None
    disabled_native_paths = _runtime_disabled_native_paths()
    foundation_packet = dense_linalg_foundation_packet()
    foundation_readiness = dense_linalg_foundation_readiness()
    foundation_status_summary = dense_linalg_foundation_status_summary()
    workspace_entry = dense_linalg_workspace_entry()
    asset_names = dense_linalg_asset_names()
    asset_paths = dense_linalg_asset_paths()
    foundation_asset_statuses = dense_linalg_foundation_asset_statuses()
    return {
        "public_surface_module": __name__,
        "public_surface_files": [str(Path(__file__).resolve())],
        "shadow_module_file_exists": shadow_module_file.exists(),
        "shared_dense_surface_aliases": ("hala.numeric", "hala.numeric.linalg", "hala.linalg"),
        "bridge_entrypoint": DENSE_LINALG_BRIDGE_ENTRYPOINT,
        "binding_surface": DENSE_LINALG_BRIDGE_ENTRYPOINT,
        "shared_native_bridge_loaded": native_loaded,
        "native_library_loaded": native_loaded,
        "native_symbol_routes": dict(_DENSE_LINALG_NATIVE_SYMBOLS),
        "native_foundation_symbols": dict(HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS),
        "native_frozen_asset_symbols": dict(HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS),
        "native_frozen_asset_symbol_presence": {
            asset_name: bool(native_loaded and getattr(lib, symbol, None) is not None)
            for asset_name, symbol in HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS.items()
        },
        "native_kernel_files": list(_DENSE_LINALG_NATIVE_KERNEL_FILES),
        "shared_native_methods": _DENSE_LINALG_SHARED_NATIVE_METHODS,
        "runtime_validated_native_methods": _DENSE_LINALG_RUNTIME_VALIDATED_NATIVE_METHODS,
        "runtime_validated_native_ready_methods": _runtime_validated_native_ready_methods(
            disabled_native_paths
        ),
        "numpy_linalg_fallback_methods": _DENSE_LINALG_NUMPY_FALLBACK_METHODS,
        "disabled_native_paths": disabled_native_paths,
        "native_eig_contract": HALA_EIG_NATIVE_CONTRACT,
        "qr_shape_contract": dict(HALA_QR_NATIVE_CONTRACT),
        "noncontiguous_dense_input_materialization_required": True,
        "native_bridge_materialization_contract": dict(
            _DENSE_NATIVE_BRIDGE_MATERIALIZATION_CONTRACT
        ),
        "native_bridge_stride_contract": _DENSE_NATIVE_BRIDGE_STRIDE_CONTRACT,
        "primary_native_bridge_blocker": dict(_DENSE_NATIVE_BRIDGE_PRIMARY_BLOCKER),
        "sparse_inputs_materialized_via_toarray": True,
        "foundation_packet_id": DENSE_LINALG_FOUNDATION_PACKET,
        "foundation_stage": DENSE_LINALG_FOUNDATION_STAGE,
        "foundation_version_semantics": DENSE_LINALG_FOUNDATION_VERSION,
        "frozen_object_ids": dense_linalg_frozen_object_ids(),
        "public_capabilities": dense_linalg_public_capabilities(),
        "internal_validation_capabilities": dense_linalg_internal_validation_capabilities(),
        "capability_contract_ids": tuple(
            item.capability_id for item in foundation_packet.capability_contracts
        ),
        "capability_contract_statuses": {
            item.capability_id: {
                "commitment": item.commitment.value,
                "status": item.status,
                "current_stage": item.current_stage,
                "promotion_stage": item.promotion_stage,
                "whole_machine_entry_required": item.whole_machine_entry_required,
            }
            for item in foundation_packet.capability_contracts
        },
        "runtime_alignment": dense_linalg_runtime_alignment(),
        "shared_foundation_alignment": dict(dense_linalg_shared_foundation_alignment()),
        "shared_writeback_item_ids": tuple(
            item.item_id for item in foundation_packet.shared_writeback_items
        ),
        "shared_writeback_destinations": {
            item.item_id: item.destination_asset
            for item in foundation_packet.shared_writeback_items
        },
        "integration_targets": dense_linalg_integration_targets(),
        "reference_profiles": dense_linalg_reference_profiles(),
        "asset_names": asset_names,
        "asset_paths": asset_paths,
        "asset_name_path_map": dict(zip(asset_names, asset_paths)),
        "foundation_asset_statuses": tuple(
            item.to_dict() for item in foundation_asset_statuses
        ),
        "foundation_asset_sources": {
            item.asset_name: item.resolved_source for item in foundation_asset_statuses
        },
        "foundation_asset_availability": {
            item.asset_name: item.available for item in foundation_asset_statuses
        },
        "hardware_evaluation_lanes": dense_linalg_hardware_evaluation_lanes(),
        "formal_frozen_objects": foundation_packet.frozen_objects,
        "formal_object_ids": tuple(item.object_id for item in foundation_packet.formal_objects),
        "workflow_ids": tuple(item.workflow_id for item in foundation_packet.workflows),
        "workflow_statuses": {item.workflow_id: item.status for item in foundation_packet.workflows},
        "workflow_entrypoints": {
            item.workflow_id: item.entrypoints for item in foundation_packet.workflows
        },
        "template_asset_ids": tuple(item.template_id for item in foundation_packet.template_assets),
        "stage_deliverable_ids": tuple(item.deliverable_id for item in foundation_packet.stage_deliverables),
        "task_ids": tuple(item.task_id for item in foundation_packet.task_sheet),
        "acceptance_case_ids": tuple(case.case_id for case in foundation_packet.acceptance_cases),
        "workspace_entry_id": foundation_packet.workspace_entry_id,
        "workspace_entry_asset": foundation_packet.workspace_entry_asset,
        "workspace_route_ids": dense_linalg_workspace_route_ids(),
        "workspace_route_targets": {
            item.route_id: item.target for item in foundation_packet.workspace_entry_routes
        },
        "workspace_entry_version_tag": workspace_entry.version_tag,
        "workspace_entry_resource_asset": workspace_entry.resource_asset_path,
        "workspace_entry_workspace_asset": workspace_entry.workspace_asset_path,
        "workspace_entry_formal_object_ids": workspace_entry.formal_object_ids,
        "workspace_entry_capability_contract_ids": workspace_entry.capability_contract_ids,
        "workspace_entry_shared_writeback_item_ids": workspace_entry.shared_writeback_item_ids,
        "workspace_entry_task_ids": workspace_entry.task_ids,
        "workspace_entry_regression_sample_ids": workspace_entry.regression_sample_ids,
        "foundation_promotion_ready": foundation_readiness.promotion_ready,
        "foundation_status": foundation_status_summary.status,
        "foundation_status_summary": foundation_status_summary.to_dict(),
        "foundation_readiness": foundation_readiness.to_dict(),
        "foundation_packet": foundation_packet.to_dict(),
        "workspace_entry": workspace_entry.to_dict(),
    }


def matrix_function_backend_report():
    """Return the current matrix-function facade, symbol, and fallback contract."""
    lib = _get_c_lib()
    method_symbol_routes = {
        "expm": "hala_expm",
        "powm": "hala_powm",
        "logm": "hala_logm",
        "sinm": "hala_sinm",
        "cosm": "hala_cosm",
        "sqrtm": "hala_sqrtm",
    }
    symbol_presence = {method: bool(lib is not None and hasattr(lib, symbol)) for method, symbol in method_symbol_routes.items()}
    ready_methods = tuple(method for method, present in symbol_presence.items() if present)
    fallback_methods = tuple(method for method, present in symbol_presence.items() if not present)
    return {
        "public_surface_module": __name__,
        "shared_surface_aliases": ("hala.numeric", "hala.numeric.linalg", "hala.linalg"),
        "bridge_entrypoint": DENSE_LINALG_BRIDGE_ENTRYPOINT,
        "native_library_loaded": lib is not None,
        "method_symbol_routes": method_symbol_routes,
        "native_symbol_presence": symbol_presence,
        "ctypes_ready_methods": ready_methods,
        "python_fallback_methods": fallback_methods,
        "result_object": "MatrixFunctionResult",
        "evidence_object": "MatrixFunctionEvidence",
    }


class _HalaArray(_ctypes.Structure):
    _fields_ = [
        ("data", _ctypes.c_void_p),
        ("shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("strides", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("ndim", _ctypes.c_int32),
        ("size", _ctypes.c_int64),
        ("dtype", _ctypes.c_int32),
        ("refcount", _ctypes.c_int32),
        ("flags", _ctypes.c_uint32),
        ("base", _ctypes.c_void_p),
    ]


class _HalaLuResult(_ctypes.Structure):
    _fields_ = [
        ("L", _ctypes.POINTER(_HalaArray)),
        ("U", _ctypes.POINTER(_HalaArray)),
        ("P", _ctypes.POINTER(_HalaArray)),
        ("piv", _ctypes.POINTER(_ctypes.c_int64)),
        ("n_swaps", _ctypes.c_int32),
    ]


class _HalaQrResult(_ctypes.Structure):
    _fields_ = [
        ("Q", _ctypes.POINTER(_HalaArray)),
        ("R", _ctypes.POINTER(_HalaArray)),
    ]


class _HalaSvdResult(_ctypes.Structure):
    _fields_ = [
        ("U", _ctypes.POINTER(_HalaArray)),
        ("S", _ctypes.POINTER(_HalaArray)),
        ("Vt", _ctypes.POINTER(_HalaArray)),
    ]


class _HalaEigResult(_ctypes.Structure):
    _fields_ = [
        ("values", _ctypes.POINTER(_HalaArray)),
        ("vectors", _ctypes.POINTER(_HalaArray)),
    ]


class _HalaLdlResult(_ctypes.Structure):
    _fields_ = [
        ("L", _ctypes.POINTER(_HalaArray)),
        ("D", _ctypes.POINTER(_HalaArray)),
        ("piv", _ctypes.POINTER(_ctypes.c_int64)),
        ("n", _ctypes.c_int32),
        ("success", _ctypes.c_bool),
    ]


class _HalaMatfuncEvidence(_ctypes.Structure):
    _fields_ = [
        ("frobenius_residual", _ctypes.c_double),
        ("spectral_norm_est", _ctypes.c_double),
        ("scaling_squarings", _ctypes.c_int32),
        ("pade_order", _ctypes.c_int32),
    ]


class _HalaMatfuncResult(_ctypes.Structure):
    _fields_ = [
        ("result", _ctypes.POINTER(_HalaArray)),
        ("evidence", _HalaMatfuncEvidence),
        ("status", _ctypes.c_int32),
    ]


@dataclass(frozen=True)
class LDLFactorizationResult:
    method: str
    lower: np.ndarray
    diagonal: np.ndarray
    pivots: np.ndarray | None
    backend: str
    diagnostics: tuple[Any, ...]

    def to_legacy(self) -> tuple[np.ndarray, np.ndarray, np.ndarray | None]:
        pivot_copy = None if self.pivots is None else self.pivots.copy()
        return self.lower, self.diagonal, pivot_copy


def matrix(data, dtype=None, copy=True):
    """Compatibility alias for ``hala.numeric.matrix.array``."""
    return Matrix(data, dtype=dtype, copy=copy)


def _as_ndarray(value: Any) -> np.ndarray:
    if isinstance(value, Matrix):
        return value.data
    if hasattr(value, "toarray"):
        return value.toarray()
    return np.asarray(value)


def _as_matrix(value: Any) -> Matrix:
    return value if isinstance(value, Matrix) else Matrix(value, copy=False)


def _as_linalg_array(value: Any) -> np.ndarray:
    array_value = np.asarray(_as_ndarray(value))
    if np.iscomplexobj(array_value):
        return np.asarray(array_value, dtype=np.complex128)
    return np.asarray(array_value, dtype=np.float64)


def _scalar_result(value: Any):
    scalar = np.asarray(value).item()
    if isinstance(scalar, complex):
        return scalar
    return float(scalar)


def _build_lu_result(
    *,
    method: str,
    permutation: Any,
    lower: Any,
    upper: Any,
) -> LUFactorizationResult:
    permutation_array = np.asarray(_as_ndarray(permutation), dtype=np.float64)
    lower_array = _as_linalg_array(lower)
    upper_array = _as_linalg_array(upper)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            permutation_array,
            name=f"{method}_permutation",
            empty_code="HALA_FACTOR_PERMUTATION_EMPTY",
            nonfinite_code="HALA_FACTOR_PERMUTATION_NONFINITE",
        ),
        dense_array_diagnostics(
            lower_array,
            name=f"{method}_lower",
            empty_code="HALA_FACTOR_LOWER_EMPTY",
            nonfinite_code="HALA_FACTOR_LOWER_NONFINITE",
        ),
        dense_array_diagnostics(
            upper_array,
            name=f"{method}_upper",
            empty_code="HALA_FACTOR_UPPER_EMPTY",
            nonfinite_code="HALA_FACTOR_UPPER_NONFINITE",
        ),
    )
    return LUFactorizationResult(
        method=method,
        permutation=permutation_array,
        lower=lower_array,
        upper=upper_array,
        diagnostics=diagnostics,
    )


def _build_qr_result(*, method: str, q: Any, r: Any) -> QRFactorizationResult:
    q_array = _as_linalg_array(q)
    r_array = _as_linalg_array(r)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            q_array,
            name=f"{method}_q",
            empty_code="HALA_FACTOR_Q_EMPTY",
            nonfinite_code="HALA_FACTOR_Q_NONFINITE",
        ),
        dense_array_diagnostics(
            r_array,
            name=f"{method}_r",
            empty_code="HALA_FACTOR_R_EMPTY",
            nonfinite_code="HALA_FACTOR_R_NONFINITE",
        ),
    )
    return QRFactorizationResult(method=method, q=q_array, r=r_array, diagnostics=diagnostics)


def _build_cholesky_result(*, method: str, factor: Any) -> CholeskyFactorizationResult:
    factor_array = _as_linalg_array(factor)
    diagnostics = dense_array_diagnostics(
        factor_array,
        name=f"{method}_factor",
        empty_code="HALA_FACTOR_CHOLESKY_EMPTY",
        nonfinite_code="HALA_FACTOR_CHOLESKY_NONFINITE",
    )
    return CholeskyFactorizationResult(
        method=method,
        factor=factor_array,
        diagnostics=diagnostics,
    )


def _build_ldl_result(
    *,
    method: str,
    lower: Any,
    diagonal: Any,
    pivots: Any,
    backend: str,
) -> LDLFactorizationResult:
    lower_array = np.asarray(_as_ndarray(lower))
    diagonal_array = np.asarray(_as_ndarray(diagonal))
    pivot_array = None if pivots is None else np.asarray(pivots, dtype=np.int64)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            lower_array,
            name=f"{method}_lower",
            empty_code="HALA_FACTOR_LOWER_EMPTY",
            nonfinite_code="HALA_FACTOR_LOWER_NONFINITE",
        ),
        dense_array_diagnostics(
            diagonal_array,
            name=f"{method}_diagonal",
            empty_code="HALA_FACTOR_DIAGONAL_EMPTY",
            nonfinite_code="HALA_FACTOR_DIAGONAL_NONFINITE",
        ),
        ()
        if pivot_array is None
        else dense_array_diagnostics(
            pivot_array,
            name=f"{method}_pivots",
            empty_code="HALA_FACTOR_PIVOTS_EMPTY",
            nonfinite_code="HALA_FACTOR_PIVOTS_NONFINITE",
        ),
    )
    return LDLFactorizationResult(
        method=method,
        lower=lower_array,
        diagonal=diagonal_array,
        pivots=pivot_array,
        backend=backend,
        diagnostics=diagnostics,
    )


def _build_svd_result(*, method: str, u: Any, s: Any, vt: Any) -> TruncatedSVDResult:
    u_array = _as_linalg_array(u)
    s_array = np.asarray(_as_ndarray(s), dtype=np.float64)
    vt_array = _as_linalg_array(vt)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            u_array,
            name=f"{method}_u",
            empty_code="HALA_SVD_U_EMPTY",
            nonfinite_code="HALA_SVD_U_NONFINITE",
        ),
        dense_array_diagnostics(
            s_array,
            name=f"{method}_s",
            empty_code="HALA_SVD_S_EMPTY",
            nonfinite_code="HALA_SVD_S_NONFINITE",
        ),
        dense_array_diagnostics(
            vt_array,
            name=f"{method}_vt",
            empty_code="HALA_SVD_VT_EMPTY",
            nonfinite_code="HALA_SVD_VT_NONFINITE",
        ),
    )
    return TruncatedSVDResult(
        method=method,
        u=u_array,
        s=s_array,
        vt=vt_array,
        diagnostics=diagnostics,
    )


def _dense_linalg_runtime_sample_id(operation: str, matrix: Any, rhs: Any = None) -> str:
    matrix_array = np.asarray(_as_ndarray(matrix))
    if matrix_array.ndim >= 2:
        rows = int(matrix_array.shape[-2])
        cols = int(matrix_array.shape[-1])
    elif matrix_array.ndim == 1:
        rows = int(matrix_array.shape[0])
        cols = 1
    else:
        rows = 0
        cols = 0

    rhs_cols = 0
    if rhs is not None:
        rhs_array = np.asarray(_as_ndarray(rhs))
        if rhs_array.ndim >= 2:
            rhs_cols = int(rhs_array.shape[-1])
        elif rhs_array.size > 0:
            rhs_cols = 1

    return f"runtime.{operation}.{rows}x{cols}.rhs{rhs_cols}.{matrix_array.dtype.name}"


def _dense_linalg_runtime_parameter_token(value: Any) -> str:
    token = format(float(value), ".12g")
    return token.replace("-", "neg").replace(".", "_")


def _attach_dense_linalg_runtime_foundation(
    *,
    result_object: Any,
    operation: str,
    matrix: Any,
    rhs: Any = None,
    sample_id: str | None = None,
) -> Any:
    modeling_workflow_id = "matrix_tensor_object_modeling"
    loading_workflow_id = "dense_sparse_preparation_loading"
    strategy_workflow_id = "decomposition_and_solver_strategy_configuration"
    resolved_sample_id = str(sample_id or _dense_linalg_runtime_sample_id(operation, matrix, rhs))
    result_pack = dense_linalg_result_object_pack(
        operation,
        matrix,
        result_object,
        rhs=rhs,
        sample_id=resolved_sample_id,
        workflow_bindings=(modeling_workflow_id, strategy_workflow_id),
    )
    cache_pack = dense_linalg_workspace_cache_pack(
        operation,
        matrix,
        result_object,
        rhs=rhs,
        sample_id=resolved_sample_id,
    )
    workflow_contracts = _workflow_contract_map()
    modeling_workflow_bundle = _workflow_bundle_from_contract(
        workflow_contracts[modeling_workflow_id],
        operation,
        resolved_sample_id,
        result_pack=result_pack,
        cache_pack=None,
    )
    loading_workflow_bundle = _workflow_bundle_from_contract(
        workflow_contracts[loading_workflow_id],
        operation,
        resolved_sample_id,
        result_pack=None,
        cache_pack=cache_pack,
    )
    strategy_workflow_bundle = _workflow_bundle_from_contract(
        workflow_contracts[strategy_workflow_id],
        operation,
        resolved_sample_id,
        result_pack=result_pack,
        cache_pack=cache_pack,
    )
    workflow_bundles = (
        modeling_workflow_bundle,
        loading_workflow_bundle,
        strategy_workflow_bundle,
    )
    package_record_map = {}
    package_record_map.update(result_pack.package_record_map())
    package_record_map.update(cache_pack.package_record_map())

    object.__setattr__(result_object, "dense_linalg_runtime_sample_id", resolved_sample_id)
    object.__setattr__(result_object, "dense_linalg_result_object_pack", result_pack)
    object.__setattr__(result_object, "dense_linalg_workspace_cache_pack", cache_pack)
    object.__setattr__(result_object, "dense_linalg_modeling_workflow_bundle", modeling_workflow_bundle)
    object.__setattr__(result_object, "dense_linalg_loading_workflow_bundle", loading_workflow_bundle)
    object.__setattr__(result_object, "dense_linalg_strategy_workflow_bundle", strategy_workflow_bundle)
    object.__setattr__(result_object, "dense_linalg_workflow_bundles", workflow_bundles)
    object.__setattr__(
        result_object,
        "dense_linalg_workflow_bundle_map",
        {bundle.workflow_id: bundle for bundle in workflow_bundles},
    )
    object.__setattr__(
        result_object,
        "dense_linalg_formal_object_records",
        result_pack.formal_object_records(),
    )
    object.__setattr__(result_object, "dense_linalg_package_record_map", package_record_map)
    object.__setattr__(
        result_object,
        "dense_linalg_package_records",
        tuple(package_record_map.values()),
    )
    object.__setattr__(
        result_object,
        "dense_linalg_workspace_targets",
        tuple(
            dict.fromkeys(
                target
                for bundle in workflow_bundles
                for target in bundle.integration_targets
            )
        ),
    )
    return result_object


def _result_or_legacy(result, return_result: bool):
    if return_result:
        return result
    return result.to_legacy()


def _result_or_runtime_foundation(
    result,
    return_result: bool,
    *,
    operation: str,
    matrix: Any,
    rhs: Any = None,
    sample_id: str | None = None,
):
    if return_result:
        return _attach_dense_linalg_runtime_foundation(
            result_object=result,
            operation=operation,
            matrix=matrix,
            rhs=rhs,
            sample_id=sample_id,
        )
    return result.to_legacy()


def _get_c_lib():
    return load_dense_linalg_bridge()


def _legacy_lu(a: Any):
    permutation, lower, upper = _legacy_lu_decomposition(_as_linalg_array(a))
    return _as_matrix(permutation), _as_matrix(lower), _as_matrix(upper)


def _decref_hala_array(lib, handle) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref.argtypes = [_ctypes.POINTER(_HalaArray)]
    lib.hala_array_decref.restype = None
    lib.hala_array_decref(handle)


def _numpy_to_hala(lib, value: Any):
    array_value = np.ascontiguousarray(np.asarray(_as_ndarray(value)))
    shape = (_ctypes.c_int64 * max(array_value.ndim, 1))(
        *([int(dim) for dim in array_value.shape] or [0])
    )
    lib.hala_array_from_data.argtypes = [
        _ctypes.c_void_p,
        _ctypes.c_int32,
        _ctypes.POINTER(_ctypes.c_int64),
        _ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = _ctypes.POINTER(_HalaArray)
    handle = lib.hala_array_from_data(
        array_value.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(array_value.ndim),
        shape,
        _ctypes.c_int32(_numpy_to_hala_dtype(array_value.dtype)),
    )
    return handle, array_value


def _hala_to_numpy(handle) -> np.ndarray | None:
    if not handle:
        return None
    array_value = handle.contents
    shape = tuple(int(array_value.shape[index]) for index in range(array_value.ndim))
    size = int(array_value.size)
    count = max(size, 1)

    dtype_map = {
        _HALA_F32: (np.float32, _ctypes.c_float, 1),
        _HALA_F64: (np.float64, _ctypes.c_double, 1),
        _HALA_C64: (np.complex64, _ctypes.c_float, 2),
        _HALA_C128: (np.complex128, _ctypes.c_double, 2),
        _HALA_I32: (np.int32, _ctypes.c_int32, 1),
        _HALA_I64: (np.int64, _ctypes.c_int64, 1),
        _HALA_U8: (np.uint8, _ctypes.c_uint8, 1),
        _HALA_BOOL: (np.bool_, _ctypes.c_uint8, 1),
    }
    dtype_entry = dtype_map.get(int(array_value.dtype))
    if dtype_entry is None:
        return None

    numpy_dtype, ctype, width = dtype_entry
    data_ptr = _ctypes.cast(array_value.data, _ctypes.POINTER(ctype))
    flat = np.ctypeslib.as_array(data_ptr, shape=(count * width,))
    copied = flat[: size * width].copy()
    if width > 1:
        copied = copied.view(numpy_dtype)
    else:
        copied = copied.astype(numpy_dtype, copy=False)
    return copied.reshape(shape)


def _native_matrix(value: Any, *, ndim: int | None = 2, square: bool = False):
    array_value = np.asarray(_as_ndarray(value))
    if ndim is not None and array_value.ndim != ndim:
        return None
    if square and array_value.ndim == 2 and array_value.shape[0] != array_value.shape[1]:
        return None
    if np.iscomplexobj(array_value):
        return None
    return np.ascontiguousarray(array_value, dtype=np.float64)


def _native_lu(a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        lib.hala_lu.argtypes = [_ctypes.POINTER(_HalaArray)]
        lib.hala_lu.restype = _HalaLuResult
        lib.hala_lu_free.argtypes = [_ctypes.POINTER(_HalaLuResult)]
        lib.hala_lu_free.restype = None

        native = lib.hala_lu(handle)
        if not native.L or not native.U or not native.P:
            return None

        return {
            "P": _hala_to_numpy(native.P),
            "L": _hala_to_numpy(native.L),
            "U": _hala_to_numpy(native.U),
        }
    finally:
        if "native" in locals():
            lib.hala_lu_free(_ctypes.byref(native))
        _decref_hala_array(lib, handle)


def _native_qr(a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a)
    if lib is None or matrix_value is None:
        return None

    expected_q_shape, expected_r_shape = expected_native_qr_shapes(matrix_value)

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        lib.hala_qr.argtypes = [_ctypes.POINTER(_HalaArray)]
        lib.hala_qr.restype = _HalaQrResult
        lib.hala_qr_free.argtypes = [_ctypes.POINTER(_HalaQrResult)]
        lib.hala_qr_free.restype = None

        native = lib.hala_qr(handle)
        if not native.Q or not native.R:
            return None

        q_array = _hala_to_numpy(native.Q)
        r_array = _hala_to_numpy(native.R)
        if q_array is None or r_array is None:
            return None
        if q_array.shape != expected_q_shape or r_array.shape != expected_r_shape:
            return None

        return {
            "Q": q_array,
            "R": r_array,
        }
    finally:
        if "native" in locals():
            lib.hala_qr_free(_ctypes.byref(native))
        _decref_hala_array(lib, handle)


def _native_cholesky(a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    result_handle = None
    try:
        lib.hala_cholesky.argtypes = [_ctypes.POINTER(_HalaArray)]
        lib.hala_cholesky.restype = _ctypes.POINTER(_HalaArray)

        result_handle = lib.hala_cholesky(handle)
        if not result_handle:
            return None
        return _hala_to_numpy(result_handle)
    finally:
        _decref_hala_array(lib, result_handle)
        _decref_hala_array(lib, handle)


def _native_svd(a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        lib.hala_svd.argtypes = [_ctypes.POINTER(_HalaArray)]
        lib.hala_svd.restype = _HalaSvdResult
        lib.hala_svd_free.argtypes = [_ctypes.POINTER(_HalaSvdResult)]
        lib.hala_svd_free.restype = None

        native = lib.hala_svd(handle)
        if not native.U or not native.S or not native.Vt:
            return None

        return {
            "U": _hala_to_numpy(native.U),
            "S": _hala_to_numpy(native.S),
            "Vt": _hala_to_numpy(native.Vt),
        }
    finally:
        if "native" in locals():
            lib.hala_svd_free(_ctypes.byref(native))
        _decref_hala_array(lib, handle)


def _ldl_reconstruction_residual(matrix: np.ndarray, lower: np.ndarray, diagonal: np.ndarray) -> float:
    reconstructed = lower @ np.diag(diagonal) @ lower.conj().T
    residual = np.linalg.norm(reconstructed - matrix)
    reference = np.linalg.norm(matrix)
    return float(residual / reference) if reference != 0.0 else float(residual)


def _is_hermitian_matrix(matrix: Any) -> bool:
    matrix_value = np.asarray(matrix)
    if matrix_value.ndim != 2 or matrix_value.shape[0] != matrix_value.shape[1]:
        return False
    scale = float(np.max(np.abs(matrix_value))) if matrix_value.size else 0.0
    tolerance = 1e-12 * max(1.0, scale)
    return bool(np.allclose(matrix_value, matrix_value.conj().T, rtol=1e-10, atol=tolerance))


def _python_ldl(a: Any):
    matrix_value = np.asarray(_as_ndarray(a))
    if matrix_value.ndim != 2 or matrix_value.shape[0] != matrix_value.shape[1]:
        raise np.linalg.LinAlgError("ldl requires a square matrix")
    if not _is_hermitian_matrix(matrix_value):
        raise np.linalg.LinAlgError("ldl requires a symmetric or Hermitian matrix")

    dtype = np.complex128 if np.iscomplexobj(matrix_value) else np.float64
    work = np.array(matrix_value, dtype=dtype, copy=True)
    n = int(work.shape[0])
    lower = np.eye(n, dtype=dtype)
    diagonal = np.zeros(n, dtype=dtype)
    scale = float(np.max(np.abs(work))) if work.size else 0.0
    pivot_tolerance = 1e-12 * max(1.0, scale)

    for col in range(n):
        diagonal_entry = work[col, col]
        if col:
            diagonal_entry -= np.dot(
                lower[col, :col] * diagonal[:col],
                lower[col, :col].conj(),
            )
        diagonal[col] = diagonal_entry
        if abs(diagonal[col]) <= pivot_tolerance:
            raise np.linalg.LinAlgError(
                "ldl factorization encountered a zero or near-zero pivot; pivoted LDL is not available"
            )

        for row in range(col + 1, n):
            update = work[row, col]
            if col:
                update -= np.dot(
                    lower[row, :col] * diagonal[:col],
                    lower[col, :col].conj(),
                )
            lower[row, col] = update / diagonal[col]

    diagonal = np.real_if_close(diagonal, tol=1000)
    residual = _ldl_reconstruction_residual(work, lower, diagonal)
    if not np.isfinite(residual) or residual > 1e-8:
        raise np.linalg.LinAlgError("ldl factorization failed the reconstruction check")
    return lower, diagonal


def _native_ldl(a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None or not _is_hermitian_matrix(matrix_value):
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        lib.hala_ldl.argtypes = [_ctypes.POINTER(_HalaArray)]
        lib.hala_ldl.restype = _HalaLdlResult
        lib.hala_ldl_free.argtypes = [_ctypes.POINTER(_HalaLdlResult)]
        lib.hala_ldl_free.restype = None

        native = lib.hala_ldl(handle)
        if not native.success or not native.L or not native.D:
            return None

        lower = _hala_to_numpy(native.L)
        diagonal = _hala_to_numpy(native.D)
        if lower is None or diagonal is None:
            return None
        if lower.shape != matrix_value.shape or diagonal.shape != (matrix_value.shape[0],):
            return None

        pivots = None
        if native.piv and native.n > 0:
            pivots = np.ctypeslib.as_array(native.piv, shape=(int(native.n),)).copy()

        residual = _ldl_reconstruction_residual(matrix_value, lower, diagonal)
        if not np.isfinite(residual) or residual > 1e-8:
            return None

        return {
            "L": lower,
            "D": diagonal,
            "pivots": pivots,
        }
    finally:
        if "native" in locals():
            lib.hala_ldl_free(_ctypes.byref(native))
        _decref_hala_array(lib, handle)


def _native_eig(a: Any, *, symmetric: bool):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None:
        return None
    if symmetric and not is_real_symmetric_matrix(matrix_value):
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        function_name = "hala_eigh" if symmetric else "hala_eig"
        function = getattr(lib, function_name, None)
        if function is None:
            return None

        function.argtypes = [_ctypes.POINTER(_HalaArray)]
        function.restype = _HalaEigResult
        lib.hala_eig_free.argtypes = [_ctypes.POINTER(_HalaEigResult)]
        lib.hala_eig_free.restype = None

        native = function(handle)
        if not native.values or not native.vectors:
            return None

        values = _hala_to_numpy(native.values)
        vectors = _hala_to_numpy(native.vectors)
        if values is None or vectors is None:
            return None
        if values.ndim != 1 or vectors.ndim != 2:
            return None
        if vectors.shape != (matrix_value.shape[0], matrix_value.shape[0]):
            return None
        if not np.all(np.isfinite(values)) or not np.all(np.isfinite(vectors)):
            return None
        if symmetric:
            eigen_basis = vectors @ np.diag(values)
            residual = np.linalg.norm(matrix_value @ vectors - eigen_basis)
            reference = np.linalg.norm(eigen_basis)
            if reference != 0.0:
                residual /= reference
            orthogonality = np.linalg.norm(vectors.T @ vectors - np.eye(vectors.shape[1]))
            if residual > 1e-8 or orthogonality > 1e-8:
                return None
        else:
            matrix_complex = np.asarray(matrix_value, dtype=np.complex128)
            vectors_complex = np.asarray(vectors, dtype=np.complex128)
            eigen_basis = vectors_complex @ np.diag(np.asarray(values, dtype=np.complex128))
            residual = np.linalg.norm(matrix_complex @ vectors_complex - eigen_basis)
            reference = np.linalg.norm(eigen_basis)
            if reference != 0.0:
                residual /= reference
            if residual > 1e-7:
                return None
            if np.linalg.matrix_rank(vectors_complex) < vectors_complex.shape[1]:
                return None

        return {
            "values": values,
            "vectors": vectors,
        }
    finally:
        if "native" in locals():
            lib.hala_eig_free(_ctypes.byref(native))
        _decref_hala_array(lib, handle)


def _native_array_unary(function_name: str, a: Any, *, square: bool = False):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=square)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    result_handle = None
    try:
        function = getattr(lib, function_name, None)
        if function is None:
            return None
        function.argtypes = [_ctypes.POINTER(_HalaArray)]
        function.restype = _ctypes.POINTER(_HalaArray)

        result_handle = function(handle)
        if not result_handle:
            return None
        return _hala_to_numpy(result_handle)
    finally:
        _decref_hala_array(lib, result_handle)
        _decref_hala_array(lib, handle)


def _free_matfunc_result(lib, native: _HalaMatfuncResult) -> None:
    if lib is None:
        return
    function = getattr(lib, "hala_matfunc_result_free", None)
    if function is None:
        _decref_hala_array(lib, native.result)
        return
    function.argtypes = [_ctypes.POINTER(_HalaMatfuncResult)]
    function.restype = None
    function(_ctypes.byref(native))


def _native_matfunc_unary(function_name: str, a: Any):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    native = _HalaMatfuncResult()
    try:
        function = getattr(lib, function_name, None)
        if function is None:
            return None
        function.argtypes = [_ctypes.POINTER(_HalaArray)]
        function.restype = _HalaMatfuncResult
        native = function(handle)
        if native.status != 0 or not native.result:
            return None
        return {
            "result": _hala_to_numpy(native.result),
            "evidence": {
                "frobenius_residual": float(native.evidence.frobenius_residual),
                "spectral_norm_est": float(native.evidence.spectral_norm_est),
                "scaling_squarings": int(native.evidence.scaling_squarings),
                "pade_order": int(native.evidence.pade_order),
            },
        }
    finally:
        _free_matfunc_result(lib, native)
        _decref_hala_array(lib, handle)


def _native_matfunc_powm(a: Any, p: float):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, square=True)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    native = _HalaMatfuncResult()
    try:
        function = getattr(lib, "hala_powm", None)
        if function is None:
            return None
        function.argtypes = [_ctypes.POINTER(_HalaArray), _ctypes.c_double]
        function.restype = _HalaMatfuncResult
        native = function(handle, _ctypes.c_double(p))
        if native.status != 0 or not native.result:
            return None
        return {
            "result": _hala_to_numpy(native.result),
            "evidence": {
                "frobenius_residual": float(native.evidence.frobenius_residual),
                "spectral_norm_est": float(native.evidence.spectral_norm_est),
                "scaling_squarings": int(native.evidence.scaling_squarings),
                "pade_order": int(native.evidence.pade_order),
            },
        }
    finally:
        _free_matfunc_result(lib, native)
        _decref_hala_array(lib, handle)


def _native_array_binary(function_name: str, a: Any, b: Any, *, square: bool = False):
    lib = _get_c_lib()
    left = _native_matrix(a, square=square)
    right = _native_matrix(b, ndim=None)
    if lib is None or left is None or right is None:
        return None

    left_handle, _ = _numpy_to_hala(lib, left)
    right_handle, _ = _numpy_to_hala(lib, right)
    if not left_handle or not right_handle:
        _decref_hala_array(lib, left_handle)
        _decref_hala_array(lib, right_handle)
        return None

    result_handle = None
    try:
        function = getattr(lib, function_name, None)
        if function is None:
            return None
        function.argtypes = [_ctypes.POINTER(_HalaArray), _ctypes.POINTER(_HalaArray)]
        function.restype = _ctypes.POINTER(_HalaArray)

        result_handle = function(left_handle, right_handle)
        if not result_handle:
            return None
        return _hala_to_numpy(result_handle)
    finally:
        _decref_hala_array(lib, result_handle)
        _decref_hala_array(lib, left_handle)
        _decref_hala_array(lib, right_handle)


def _native_scalar(
    function_name: str,
    a: Any,
    *,
    ord_value: int | None = None,
    ndim: int | None = 2,
    square: bool = False,
):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a, ndim=ndim, square=square)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        function = getattr(lib, function_name, None)
        if function is None:
            return None

        if ord_value is None:
            function.argtypes = [_ctypes.POINTER(_HalaArray)]
            function.restype = _ctypes.c_double
            return float(function(handle))

        function.argtypes = [_ctypes.POINTER(_HalaArray), _ctypes.c_int]
        function.restype = _ctypes.c_double
        return float(function(handle, _ctypes.c_int(ord_value)))
    finally:
        _decref_hala_array(lib, handle)


def _native_rank(a: Any, tol: float):
    lib = _get_c_lib()
    matrix_value = _native_matrix(a)
    if lib is None or matrix_value is None:
        return None

    handle, _ = _numpy_to_hala(lib, matrix_value)
    if not handle:
        return None

    try:
        lib.hala_rank.argtypes = [_ctypes.POINTER(_HalaArray), _ctypes.c_double]
        lib.hala_rank.restype = _ctypes.c_int64
        return int(lib.hala_rank(handle, _ctypes.c_double(float(tol))))
    finally:
        _decref_hala_array(lib, handle)


def block(blocks):
    """Dense block assembly helper."""
    return Matrix(
        np.block([[_as_ndarray(item) for item in row] for row in blocks]),
        copy=False,
    )


def hstack(blocks):
    """Dense horizontal stack helper."""
    return Matrix(np.hstack([_as_ndarray(item) for item in blocks]), copy=False)


def vstack(blocks):
    """Dense vertical stack helper."""
    return Matrix(np.vstack([_as_ndarray(item) for item in blocks]), copy=False)


def kron(a, b):
    """Dispatch Kronecker products to dense or sparse backends."""
    if isinstance(a, SparseMatrix) or isinstance(b, SparseMatrix):
        return _sparse_kron(a, b)
    return Matrix(np.kron(_as_ndarray(a), _as_ndarray(b)), copy=False)


def lu(a, return_result: bool = False):
    """Compute LU factorization and optionally return the formal result object."""
    native = _native_lu(a)
    if native is None:
        permutation, lower, upper = _legacy_lu(a)
        result = _build_lu_result(
            method="lu",
            permutation=_as_ndarray(permutation),
            lower=_as_ndarray(lower),
            upper=_as_ndarray(upper),
        )
    else:
        result = _build_lu_result(
            method="lu",
            permutation=native["P"],
            lower=native["L"],
            upper=native["U"],
        )
    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="lu",
        matrix=a,
    )
    if return_result:
        return legacy_result
    permutation, lower, upper = legacy_result
    return _as_matrix(permutation), _as_matrix(lower), _as_matrix(upper)


def qr(a, mode: str = "reduced", return_result: bool = False):
    """Compute QR factorization and optionally return the formal result object."""
    native = _native_qr(a)
    if native is None:
        q_array, r_array = np.linalg.qr(_as_linalg_array(a), mode=mode)
    else:
        q_array = native["Q"]
        r_array = native["R"]

    if mode == "reduced":
        matrix_value = _native_matrix(a)
        if matrix_value is None:
            matrix_value = _as_linalg_array(a)
        k_value = min(matrix_value.shape[0], matrix_value.shape[1])
        q_array = q_array[:, :k_value]
        r_array = r_array[:k_value, :]
    elif mode != "complete":
        raise ValueError("mode must be 'reduced' or 'complete'")

    result = _build_qr_result(method="qr", q=q_array, r=r_array)
    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="qr",
        matrix=a,
    )
    if return_result:
        return legacy_result
    q_value, r_value = legacy_result
    return _as_matrix(q_value), _as_matrix(r_value)


def cholesky(a, lower: bool = True, return_result: bool = False):
    """Compute Cholesky factorization and optionally return the formal result object."""
    factor = _native_cholesky(a)
    if factor is None:
        factor = np.linalg.cholesky(_as_linalg_array(a))
    if not lower:
        factor = np.asarray(factor).conj().T

    result = _build_cholesky_result(method="cholesky", factor=factor)
    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="cholesky",
        matrix=a,
    )
    if return_result:
        return legacy_result
    return _as_matrix(legacy_result)


def ldl(a, return_result: bool = False):
    """Compute an LDL^H factorization of a symmetric or Hermitian matrix."""
    native = _native_ldl(a)
    if native is None:
        lower_array, diagonal_array = _python_ldl(a)
        pivots = None
        backend = "python"
    else:
        lower_array = native["L"]
        diagonal_array = native["D"]
        pivots = native["pivots"]
        backend = "native"

    result = _build_ldl_result(
        method="ldl",
        lower=lower_array,
        diagonal=diagonal_array,
        pivots=pivots,
        backend=backend,
    )
    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="ldl",
        matrix=a,
    )
    if return_result:
        return legacy_result
    lower_value, diagonal_value, pivots_value = legacy_result
    return _as_matrix(lower_value), _as_matrix(diagonal_value), pivots_value


def svd(a, full_matrices: bool = False, compute_uv: bool = True, return_result: bool = False):
    """Compute singular value decomposition with a reduced-shape public default."""
    native = _native_svd(a)
    if native is None:
        if not compute_uv and not return_result:
            singular_values = np.linalg.svd(
                _as_linalg_array(a),
                full_matrices=full_matrices,
                compute_uv=False,
            )
            return _as_matrix(singular_values)
        u_array, s_array, vt_array = np.linalg.svd(
            _as_linalg_array(a),
            full_matrices=True,
            compute_uv=True,
        )
    else:
        u_array = native["U"]
        s_array = native["S"]
        vt_array = native["Vt"]

    k_value = int(s_array.shape[0])
    if not full_matrices:
        u_array = u_array[:, :k_value]
        vt_array = vt_array[:k_value, :]

    result = _build_svd_result(method="svd", u=u_array, s=s_array, vt=vt_array)
    if return_result:
        return _result_or_runtime_foundation(
            result,
            True,
            operation="svd",
            matrix=a,
        )
    if not compute_uv:
        return _as_matrix(result.s)
    return _as_matrix(result.u), _as_matrix(result.s), _as_matrix(result.vt)


def eig(a, return_result: bool = False):
    """Compute eigenvalues/eigenvectors and optionally return the formal result object."""
    array_value = _as_linalg_array(a)
    values, vectors = np.linalg.eig(array_value)
    result = build_eigen_solve_result(
        method="eig",
        values=values,
        vectors=vectors,
    )

    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="eig",
        matrix=a,
    )
    if return_result:
        return legacy_result
    values_value, vectors_value = legacy_result
    return _as_matrix(values_value), _as_matrix(vectors_value)


def eigh(a, return_result: bool = False):
    """Compute symmetric eigen solve and optionally return the formal result object."""
    array_value = _as_linalg_array(a)
    native = _native_eig(array_value, symmetric=True) if is_real_symmetric_matrix(array_value) else None
    if native is None:
        values, vectors = np.linalg.eigh(array_value)
        result = build_eigen_solve_result(
            method="eigh",
            values=values,
            vectors=vectors,
        )
    else:
        result = build_eigen_solve_result(
            method="eigh",
            values=native["values"],
            vectors=native["vectors"],
        )

    legacy_result = _result_or_runtime_foundation(
        result,
        return_result,
        operation="eigh",
        matrix=a,
    )
    if return_result:
        return legacy_result
    values_value, vectors_value = legacy_result
    return _as_matrix(values_value), _as_matrix(vectors_value)


def eigvals(a):
    """Return matrix eigenvalues."""
    try:
        values, _ = eig(a)
        return values
    except Exception:
        return _as_matrix(np.linalg.eigvals(_as_linalg_array(a)))


def eigvalsh(a):
    """Return eigenvalues of a symmetric or Hermitian matrix."""
    values, _ = eigh(a)
    return values


def solve(a, b, return_result: bool = False):
    """Solve dense linear systems with native fallback when available."""
    a_array = _as_linalg_array(a)
    b_array = _as_linalg_array(b)
    native = _native_array_binary("hala_solve", a, b, square=True)
    if native is not None:
        solution_array = np.asarray(native)
        backend = "native"
    else:
        solution_array = np.linalg.solve(a_array, b_array)
        backend = "numpy"

    solution_matrix = _as_matrix(solution_array)
    if return_result:
        return _attach_dense_linalg_runtime_foundation(
            result_object=build_direct_solve_result(
                method="solve",
                solution=solution_matrix.data,
                residual_norm=float(np.linalg.norm(a_array @ solution_array - b_array)),
                backend=backend,
                legacy_solution=solution_matrix,
            ),
            operation="solve",
            matrix=a_array,
            rhs=b_array,
        )
    return solution_matrix


def lstsq(a, b, rcond=None, return_result: bool = False):
    """Solve dense least-squares problems while keeping the historical payload."""
    native_solution = _native_array_binary("hala_lstsq", a, b)
    if native_solution is None:
        backend = "numpy"
        a_array = _as_linalg_array(a)
        b_array = _as_linalg_array(b)
        solution, residuals, rank_value, singular_values = np.linalg.lstsq(
            a_array,
            b_array,
            rcond=rcond,
        )
    else:
        backend = "native"
        a_array = _as_linalg_array(a)
        b_array = _as_linalg_array(b)
        solution = np.asarray(native_solution)
        singular_values = np.asarray(_as_ndarray(svd(a, compute_uv=False)), dtype=np.float64)
        singular_value_max = 0.0 if singular_values.size == 0 else float(np.max(singular_values))
        cutoff = (np.finfo(float).eps * max(a_array.shape) if rcond is None else rcond) * singular_value_max
        rank_value = int(np.sum(singular_values > cutoff))
        residual = b_array - a_array @ solution
        residual_energy = np.real(residual.conj() * residual)
        residuals = (
            np.sum(residual_energy, axis=0)
            if residual.ndim > 1
            else np.array([np.sum(residual_energy)], dtype=np.float64)
        )

    residual_array = np.asarray(residuals)
    solution_matrix = _as_matrix(solution)
    residual_matrix = _as_matrix(residual_array)
    singular_matrix = _as_matrix(np.asarray(singular_values))
    legacy_payload = (
        solution_matrix,
        residual_matrix,
        int(rank_value),
        singular_matrix,
    )

    if return_result:
        column_count = int(a_array.shape[1]) if a_array.ndim > 1 else 1
        return _attach_dense_linalg_runtime_foundation(
            result_object=build_least_squares_result(
                method="lstsq",
                solution=solution,
                residuals=residual_array,
                rank=rank_value,
                singular_values=singular_values,
                column_count=column_count,
                backend=backend,
                legacy_payload=legacy_payload,
            ),
            operation="lstsq",
            matrix=a_array,
            rhs=b_array,
        )

    return legacy_payload


def inv(a):
    """Return the matrix inverse."""
    native = _native_array_unary("hala_inv", a, square=True)
    if native is not None:
        return _as_matrix(native)
    return _as_matrix(np.linalg.inv(_as_linalg_array(a)))


def pinv(a, rcond: float = 1e-15):
    """Return the Moore-Penrose pseudoinverse."""
    native = _native_array_unary("hala_pinv", a)
    if native is not None:
        return _as_matrix(native)
    return _as_matrix(np.linalg.pinv(_as_linalg_array(a), rcond=rcond))


def det(a):
    """Return the determinant."""
    native = _native_scalar("hala_det", a, ndim=2, square=True)
    if native is not None:
        return native
    return _scalar_result(np.linalg.det(_as_linalg_array(a)))


def trace(a, offset: int = 0):
    """Return the matrix trace."""
    if offset == 0:
        native = _native_scalar("hala_trace", a, ndim=2, square=False)
        if native is not None:
            return native
    return _scalar_result(np.trace(_as_linalg_array(a), offset=offset))


def norm(a, ord=None, axis=None, keepdims: bool = False):
    """Return matrix or vector norms while preserving NumPy-compatible semantics."""
    if axis is None and not keepdims:
        ord_value = None
        if ord in (None, "fro"):
            ord_value = 0
        elif ord in (1, 2, -1):
            ord_value = int(ord)

        if ord_value is not None:
            native = _native_scalar("hala_norm", a, ord_value=ord_value, ndim=None)
            if native is not None:
                return native

    result = np.linalg.norm(_as_linalg_array(a), ord=ord, axis=axis, keepdims=keepdims)
    return _as_matrix(result) if isinstance(result, np.ndarray) else float(result)


def rank(a, tol: float | None = None):
    """Return the numerical rank."""
    array_value = _as_linalg_array(a)
    if tol is None:
        singular_values = np.asarray(_as_ndarray(svd(array_value, compute_uv=False)), dtype=np.float64)
        tol = 0.0 if singular_values.size == 0 else singular_values[0] * max(array_value.shape) * np.finfo(float).eps

    native = _native_rank(array_value, tol)
    if native is not None:
        return native
    return int(np.linalg.matrix_rank(array_value, tol=tol))


def cond(a, p=None):
    """Return the matrix condition number."""
    if p in (None, 2):
        native = _native_scalar("hala_cond", a, ndim=2, square=True)
        if native is not None:
            return native
    return float(np.linalg.cond(_as_linalg_array(a), p=p))


def matrix_power(a, n: int):
    """Return the integer matrix power."""
    return _as_matrix(np.linalg.matrix_power(_as_linalg_array(a), n))


def _matrix_result(value: np.ndarray | Any) -> Matrix:
    array_value = np.asarray(value)
    if np.iscomplexobj(array_value):
        array_value = np.real_if_close(array_value, tol=1000)
    return _as_matrix(array_value)


def _matrix_function_commutator_residual(input_array: Any, result_array: Any) -> float:
    input_value = np.asarray(input_array)
    result_value = np.asarray(result_array)
    commutator = result_value @ input_value - input_value @ result_value
    denominator = np.linalg.norm(input_value, ord="fro")
    numerator = np.linalg.norm(commutator, ord="fro")
    if denominator <= 1e-300:
        return float(numerator)
    return float(numerator / denominator)


def _matrix_function_spectral_norm_est(result_array: Any) -> float:
    return float(np.linalg.norm(np.asarray(result_array), ord=2))


def _matrix_function_result(
    *,
    method: str,
    input_array: Any,
    result_array: Any,
    backend: str,
    evidence: MatrixFunctionEvidence | dict[str, Any] | None = None,
):
    result_value = np.asarray(result_array)
    if isinstance(evidence, MatrixFunctionEvidence):
        evidence_payload = {
            "frobenius_residual": evidence.frobenius_residual,
            "spectral_norm_est": evidence.spectral_norm_est,
            "scaling_squarings": evidence.scaling_squarings,
            "pade_order": evidence.pade_order,
        }
    elif evidence is None:
        evidence_payload = {}
    else:
        evidence_payload = dict(evidence)

    legacy_result = _matrix_result(result_value)
    return build_matrix_function_result(
        method=method,
        result=result_value,
        frobenius_residual=evidence_payload.get(
            "frobenius_residual",
            _matrix_function_commutator_residual(input_array, result_value),
        ),
        spectral_norm_est=evidence_payload.get(
            "spectral_norm_est",
            _matrix_function_spectral_norm_est(result_value),
        ),
        scaling_squarings=evidence_payload.get("scaling_squarings", 0),
        pade_order=evidence_payload.get("pade_order", 0),
        backend=backend,
        legacy_result=legacy_result,
    )


def expm(a, return_result: bool = False):
    """Return the matrix exponential."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_unary("hala_expm", a)
    if native is not None:
        result = _matrix_function_result(
            method="expm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="expm",
            matrix=input_array,
        )
    source_value = input_array
    dtype = np.complex128 if np.iscomplexobj(source_value) else np.float64
    array_value = np.asarray(source_value, dtype=dtype)
    norm_value = np.linalg.norm(array_value, ord=np.inf)
    scale = max(0, int(np.ceil(np.log2(norm_value + 1e-16))))
    scaled = array_value / (2 ** scale)
    identity = np.eye(array_value.shape[0], dtype=dtype)
    result = identity.copy()
    term = identity.copy()
    for order in range(1, 20):
        term = term @ scaled / order
        result = result + term
        if np.linalg.norm(term, ord=np.inf) < 1e-16:
            break
    for _ in range(scale):
        result = result @ result
    result_object = _matrix_function_result(
        method="expm",
        input_array=input_array,
        result_array=result,
        backend="python",
        evidence={"scaling_squarings": scale, "pade_order": 0},
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="expm",
        matrix=input_array,
    )


def logm(a, return_result: bool = False):
    """Return the matrix logarithm."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_unary("hala_logm", a)
    if native is not None:
        result = _matrix_function_result(
            method="logm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="logm",
            matrix=input_array,
        )
    array_value = np.asarray(input_array, dtype=np.complex128)
    identity = np.eye(array_value.shape[0], dtype=np.complex128)
    reduced = array_value.copy()
    scale = 0
    while np.linalg.norm(reduced - identity, ord=np.inf) > 0.5:
        y_value = reduced.copy()
        z_value = identity.copy()
        for _ in range(50):
            y_next = 0.5 * (y_value + np.linalg.inv(z_value))
            z_next = 0.5 * (z_value + np.linalg.inv(y_value))
            if np.linalg.norm(y_next - y_value, ord=np.inf) < 1e-15:
                break
            y_value, z_value = y_next, z_next
        reduced = y_value
        scale += 1

    delta = reduced - identity
    result = np.zeros_like(delta)
    power = delta.copy()
    for order in range(1, 60):
        result = result + ((-1) ** (order + 1)) * power / order
        power = power @ delta
        if np.linalg.norm(power / (order + 1), ord=np.inf) < 1e-15:
            break
    result = result * (2 ** scale)
    result_object = _matrix_function_result(
        method="logm",
        input_array=input_array,
        result_array=result,
        backend="python",
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="logm",
        matrix=input_array,
    )


def sqrtm(a, return_result: bool = False):
    """Return the principal matrix square root."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_unary("hala_sqrtm", a)
    if native is not None:
        result = _matrix_function_result(
            method="sqrtm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="sqrtm",
            matrix=input_array,
        )
    array_value = np.asarray(input_array, dtype=np.complex128)
    identity = np.eye(array_value.shape[0], dtype=np.complex128)
    y_value = array_value.copy()
    z_value = identity.copy()
    for _ in range(100):
        y_next = 0.5 * (y_value + np.linalg.inv(z_value))
        z_next = 0.5 * (z_value + np.linalg.inv(y_value))
        if np.linalg.norm(y_next - y_value, ord=np.inf) < 1e-15:
            break
        y_value, z_value = y_next, z_next
    result_object = _matrix_function_result(
        method="sqrtm",
        input_array=input_array,
        result_array=y_value,
        backend="python",
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="sqrtm",
        matrix=input_array,
    )


def powm(a, p: float, return_result: bool = False):
    """Return the real-scalar matrix power."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_powm(a, p)
    if native is not None:
        result = _matrix_function_result(
            method="powm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="powm",
            matrix=input_array,
            sample_id=(
                f"{_dense_linalg_runtime_sample_id('powm', input_array)}"
                f".power{_dense_linalg_runtime_parameter_token(p)}"
            ),
        )
    log_value = np.asarray(logm(a).data)
    exp_result = expm(log_value * p, return_result=True)
    result_object = _matrix_function_result(
        method="powm",
        input_array=input_array,
        result_array=exp_result.result,
        backend=exp_result.backend,
        evidence=exp_result.evidence,
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="powm",
        matrix=input_array,
        sample_id=(
            f"{_dense_linalg_runtime_sample_id('powm', input_array)}"
            f".power{_dense_linalg_runtime_parameter_token(p)}"
        ),
    )


def sinm(a, return_result: bool = False):
    """Return the matrix sine."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_unary("hala_sinm", a)
    if native is not None:
        result = _matrix_function_result(
            method="sinm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="sinm",
            matrix=input_array,
        )
    array_value = np.asarray(input_array, dtype=np.complex128)
    positive = np.asarray(expm(1j * array_value).data, dtype=np.complex128)
    negative = np.asarray(expm(-1j * array_value).data, dtype=np.complex128)
    result_object = _matrix_function_result(
        method="sinm",
        input_array=input_array,
        result_array=(positive - negative) / (2j),
        backend="python",
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="sinm",
        matrix=input_array,
    )


def cosm(a, return_result: bool = False):
    """Return the matrix cosine."""
    input_array = _as_linalg_array(a)
    native = _native_matfunc_unary("hala_cosm", a)
    if native is not None:
        result = _matrix_function_result(
            method="cosm",
            input_array=input_array,
            result_array=native["result"],
            backend="c_ctypes",
            evidence=native["evidence"],
        )
        return _result_or_runtime_foundation(
            result,
            return_result,
            operation="cosm",
            matrix=input_array,
        )
    array_value = np.asarray(input_array, dtype=np.complex128)
    positive = np.asarray(expm(1j * array_value).data, dtype=np.complex128)
    negative = np.asarray(expm(-1j * array_value).data, dtype=np.complex128)
    result_object = _matrix_function_result(
        method="cosm",
        input_array=input_array,
        result_array=(positive + negative) / 2.0,
        backend="python",
    )
    return _result_or_runtime_foundation(
        result_object,
        return_result,
        operation="cosm",
        matrix=input_array,
    )


def spectral_radius(a):
    """Return the spectral radius of a matrix."""
    values = eigvals(a)
    values_arr = values.data if isinstance(values, Matrix) else np.asarray(values)
    return float(np.max(np.abs(values_arr)))


eye_sparse = speye
diags = spdiags
random_sparse = sprand
sparse_lu = splu
sparse_cholesky = spchol
sparse_solve_triangular = spsolve_triangular
bandwidth = estimate_bandwidth
is_symmetric = issymmetric
sparsity_pattern = spy


for _name in _tensor.__all__:
    globals()[_name] = getattr(_tensor, _name)


matrix_norm = norm
condition_number = cond


def _sync_numeric_dense_aliases():
    numeric_module = _sys.modules.get("hala.numeric")
    if numeric_module is None or not hasattr(numeric_module, "_sync_dense_linalg_aliases"):
        return
    numeric_module._sync_dense_linalg_aliases(_sys.modules[__name__])


_sync_numeric_dense_aliases()


__all__ = [
    "Matrix",
    "DirectSolveResult",
    "LeastSquaresResult",
    "LUFactorizationResult",
    "MatrixFunctionEvidence",
    "MatrixFunctionResult",
    "QRFactorizationResult",
    "CholeskyFactorizationResult",
    "LDLFactorizationResult",
    "EigenSolveResult",
    "TruncatedSVDResult",
    "matrix",
    "eye",
    "zeros",
    "ones",
    "diag",
    "rand",
    "randn",
    "block",
    "hstack",
    "vstack",
    "kron",
    "DENSE_LINALG_FOUNDATION_PACKET",
    "DENSE_LINALG_FOUNDATION_STAGE",
    "DENSE_LINALG_FOUNDATION_VERSION",
    "DenseAcceptanceCase",
    "DenseLinalgAcceptanceEvaluation",
    "DenseLinalgAcceptanceGate",
    "DenseLinalgAcceptanceReport",
    "DenseLinalgCapabilityContract",
    "DenseLinalgCommitmentLevel",
    "DenseLinalgExternalBridgePlan",
    "DenseLinalgExternalBridgePolicy",
    "DenseLinalgFoundationAssetStatus",
    "DenseLinalgFoundationFreezeChecklist",
    "DenseLinalgFoundationReadiness",
    "DenseLinalgFoundationStatusSummary",
    "DenseLayoutDescriptor",
    "DenseLinalgFoundationPacket",
    "DenseLinalgFormalObject",
    "DenseLinalgGateDimension",
    "DenseLinalgGateEvaluation",
    "DenseLinalgRegressionSamplePack",
    "DenseLinalgResultObjectPack",
    "DenseLinalgSharedWritebackItem",
    "DenseLinalgStageDeliverable",
    "DenseLinalgTaskSheetEntry",
    "DenseLinalgTemplateAsset",
    "DenseLinalgWorkflowBundle",
    "DenseLinalgWorkflowContract",
    "DenseLinalgWorkspaceCachePack",
    "DenseLinalgWorkspaceEntry",
    "DenseLinalgWorkspaceRoute",
    "DenseMatrixPropertyArchive",
    "DenseResultValidationReport",
    "DenseValidationMode",
    "DenseWorkspaceBudgetEntry",
    "DenseWorkspaceBudgetTable",
    "DenseWorkspaceStrategy",
    "dense_linalg_backend_report",
    "matrix_function_backend_report",
    "dense_linalg_acceptance_case",
    "dense_linalg_acceptance_case_result",
    "dense_linalg_acceptance_case_results",
    "dense_linalg_acceptance_case_ids",
    "dense_linalg_acceptance_cases",
    "dense_linalg_acceptance_gate",
    "dense_linalg_acceptance_gates",
    "dense_linalg_acceptance_report",
    "dense_linalg_acceptance_suite",
    "dense_linalg_asset",
    "dense_linalg_asset_names",
    "dense_linalg_assets",
    "dense_linalg_asset_paths",
    "dense_linalg_foundation_asset_status",
    "dense_linalg_foundation_asset_statuses",
    "dense_linalg_build_regression_sample_pack",
    "dense_linalg_capability_contract",
    "dense_linalg_capability_contract_ids",
    "dense_linalg_capability_contracts_for_promotion_stage",
    "dense_linalg_capability_contracts_for_shared_foundation_dependency",
    "dense_linalg_capability_contracts_for_workflow_lane",
    "dense_linalg_capability_contracts",
    "dense_linalg_external_bridge_ids",
    "dense_linalg_external_bridge_policies",
    "dense_linalg_external_bridge_policy",
    "dense_linalg_external_bridge_plan",
    "dense_linalg_external_bridge_plans",
    "dense_linalg_external_bridge_plans_for_replacement_stage",
    "dense_linalg_external_bridge_plans_for_scope",
    "dense_linalg_formal_object",
    "dense_linalg_formal_object_ids",
    "dense_linalg_formal_objects_for_workflow_lane",
    "dense_linalg_foundation_blocking_items",
    "dense_linalg_foundation_freeze_checklist",
    "dense_linalg_foundation_freeze_checklist_for_workflow",
    "dense_linalg_foundation_gate_status",
    "dense_linalg_foundation_promotion_ready",
    "dense_linalg_foundation_readiness",
    "dense_linalg_foundation_status_summary",
    "dense_linalg_foundation_packet",
    "dense_linalg_frozen_object_ids",
    "dense_linalg_formal_objects",
    "dense_linalg_hardware_evaluation_lanes",
    "dense_linalg_integration_targets",
    "dense_linalg_internal_validation_capability_ids",
    "dense_linalg_internal_validation_capability_contracts",
    "dense_linalg_internal_validation_capabilities",
    "dense_linalg_loading_workflow_bundle",
    "dense_linalg_public_capability_contracts",
    "dense_linalg_public_capability_ids",
    "dense_linalg_public_capabilities",
    "dense_linalg_public_regression_samples",
    "dense_linalg_reference_profiles",
    "dense_linalg_modeling_workflow_bundle",
    "dense_linalg_regression_sample_formal_object_record",
    "dense_linalg_regression_sample_formal_object_record_map",
    "dense_linalg_regression_sample_formal_object_records",
    "dense_linalg_regression_sample_package_record",
    "dense_linalg_regression_sample_package_record_map",
    "dense_linalg_regression_sample_package_records",
    "dense_linalg_regression_sample",
    "dense_linalg_regression_sample_ids",
    "dense_linalg_regression_samples",
    "dense_linalg_regression_sample_packs",
    "dense_linalg_result_object_pack",
    "dense_linalg_runtime_alignment",
    "dense_linalg_shared_foundation_alignment",
    "dense_linalg_shared_writeback_item",
    "dense_linalg_shared_writeback_item_ids",
    "dense_linalg_shared_writeback_items",
    "dense_linalg_shared_writeback_items_for_shared_foundation_area",
    "dense_linalg_shared_writeback_items_for_workflow_lane",
    "dense_linalg_stage_deliverable",
    "dense_linalg_stage_deliverable_ids",
    "dense_linalg_stage_deliverables",
    "dense_linalg_strategy_workflow_bundle",
    "dense_linalg_task",
    "dense_linalg_task_ids",
    "dense_linalg_public_task_sheet",
    "dense_linalg_task_sheet",
    "dense_linalg_task_sheet_for_operation",
    "dense_linalg_task_sheet_for_required_output",
    "dense_linalg_task_sheet_for_role",
    "dense_linalg_task_sheet_for_workflow_lane",
    "dense_linalg_template_asset",
    "dense_linalg_template_asset_ids",
    "dense_linalg_template_assets",
    "dense_linalg_workflow_contract",
    "dense_linalg_workflow_contracts_for_entrypoint",
    "dense_linalg_workflow_contracts_for_formal_object",
    "dense_linalg_workflow_contracts_for_output",
    "dense_linalg_workflow_bundle",
    "dense_linalg_workflow_contracts",
    "dense_linalg_workflow_ids",
    "dense_linalg_whole_machine_entry_capability_contracts",
    "dense_linalg_workspace_cache_pack",
    "dense_linalg_workspace_entry",
    "dense_linalg_workspace_entry_formal_object_record",
    "dense_linalg_workspace_entry_formal_object_record_map",
    "dense_linalg_workspace_entry_formal_object_records",
    "dense_linalg_workspace_entry_package_record",
    "dense_linalg_workspace_entry_package_record_map",
    "dense_linalg_workspace_entry_package_records",
    "dense_linalg_workspace_route_ids",
    "dense_linalg_workspace_route",
    "dense_linalg_workspace_route_for_package",
    "dense_linalg_workspace_route_payload_for_package",
    "dense_linalg_workspace_route_payload_for_sample",
    "dense_linalg_workspace_route_payload_for_target",
    "dense_linalg_workspace_route_payload_map_for_sample",
    "dense_linalg_workspace_route_payloads_for_sample",
    "dense_linalg_workspace_routes_for_required_object",
    "dense_linalg_workspace_route_for_target",
    "dense_linalg_workspace_routes",
    "hala_dense_linalg_acceptance_case",
    "hala_dense_linalg_acceptance_case_result",
    "hala_dense_linalg_acceptance_case_results",
    "hala_dense_linalg_acceptance_case_ids",
    "hala_dense_linalg_acceptance_cases",
    "hala_dense_linalg_acceptance_gate",
    "hala_dense_linalg_acceptance_gates",
    "hala_dense_linalg_acceptance_report",
    "hala_dense_linalg_acceptance_suite",
    "hala_dense_linalg_asset",
    "hala_dense_linalg_asset_names",
    "hala_dense_linalg_assets",
    "hala_dense_linalg_asset_paths",
    "hala_dense_linalg_foundation_asset_status",
    "hala_dense_linalg_foundation_asset_statuses",
    "hala_dense_linalg_capability_contracts",
    "hala_dense_linalg_capability_contract",
    "hala_dense_linalg_capability_contract_ids",
    "hala_dense_linalg_capability_contracts_for_promotion_stage",
    "hala_dense_linalg_capability_contracts_for_shared_foundation_dependency",
    "hala_dense_linalg_capability_contracts_for_workflow_lane",
    "hala_dense_linalg_external_bridge_ids",
    "hala_dense_linalg_external_bridge_policies",
    "hala_dense_linalg_external_bridge_policy",
    "hala_dense_linalg_external_bridge_plans",
    "hala_dense_linalg_external_bridge_plan",
    "hala_dense_linalg_external_bridge_plans_for_replacement_stage",
    "hala_dense_linalg_external_bridge_plans_for_scope",
    "hala_dense_linalg_foundation_blocking_items",
    "hala_dense_linalg_foundation_freeze_checklist",
    "hala_dense_linalg_foundation_freeze_checklist_for_workflow",
    "hala_dense_linalg_foundation_gate_status",
    "hala_dense_linalg_foundation_packet",
    "hala_dense_linalg_foundation_promotion_ready",
    "hala_dense_linalg_foundation_readiness",
    "hala_dense_linalg_foundation_status_summary",
    "hala_dense_linalg_formal_objects",
    "hala_dense_linalg_formal_object",
    "hala_dense_linalg_formal_object_ids",
    "hala_dense_linalg_formal_objects_for_workflow_lane",
    "hala_dense_linalg_frozen_object_ids",
    "hala_dense_linalg_hardware_evaluation_lanes",
    "hala_dense_linalg_integration_targets",
    "hala_dense_linalg_internal_validation_capability_ids",
    "hala_dense_linalg_internal_validation_capability_contracts",
    "hala_dense_linalg_internal_validation_capabilities",
    "hala_dense_linalg_loading_workflow_bundle",
    "hala_dense_linalg_modeling_workflow_bundle",
    "hala_dense_linalg_public_capability_contracts",
    "hala_dense_linalg_public_capability_ids",
    "hala_dense_linalg_public_capabilities",
    "hala_dense_linalg_public_regression_samples",
    "hala_dense_linalg_reference_profiles",
    "hala_dense_linalg_regression_sample_formal_object_record",
    "hala_dense_linalg_regression_sample_formal_object_record_map",
    "hala_dense_linalg_regression_sample_formal_object_records",
    "hala_dense_linalg_regression_sample_package_record",
    "hala_dense_linalg_regression_sample_package_record_map",
    "hala_dense_linalg_regression_sample_package_records",
    "hala_dense_linalg_regression_sample",
    "hala_dense_linalg_regression_sample_ids",
    "hala_dense_linalg_regression_samples",
    "hala_dense_linalg_runtime_alignment",
    "hala_dense_linalg_shared_foundation_alignment",
    "hala_dense_linalg_shared_writeback_items",
    "hala_dense_linalg_shared_writeback_item",
    "hala_dense_linalg_shared_writeback_item_ids",
    "hala_dense_linalg_shared_writeback_items_for_shared_foundation_area",
    "hala_dense_linalg_shared_writeback_items_for_workflow_lane",
    "hala_dense_linalg_stage_deliverables",
    "hala_dense_linalg_stage_deliverable",
    "hala_dense_linalg_stage_deliverable_ids",
    "hala_dense_linalg_task_sheet",
    "hala_dense_linalg_task",
    "hala_dense_linalg_task_ids",
    "hala_dense_linalg_public_task_sheet",
    "hala_dense_linalg_task_sheet_for_operation",
    "hala_dense_linalg_task_sheet_for_required_output",
    "hala_dense_linalg_task_sheet_for_role",
    "hala_dense_linalg_task_sheet_for_workflow_lane",
    "hala_dense_linalg_template_assets",
    "hala_dense_linalg_template_asset",
    "hala_dense_linalg_template_asset_ids",
    "hala_dense_linalg_workflow_contracts",
    "hala_dense_linalg_workflow_contract",
    "hala_dense_linalg_workflow_contracts_for_entrypoint",
    "hala_dense_linalg_workflow_contracts_for_formal_object",
    "hala_dense_linalg_workflow_contracts_for_output",
    "hala_dense_linalg_workflow_ids",
    "hala_dense_linalg_workflow_bundle",
    "hala_dense_linalg_strategy_workflow_bundle",
    "hala_dense_linalg_whole_machine_entry_capability_contracts",
    "hala_dense_linalg_workspace_entry",
    "hala_dense_linalg_workspace_entry_formal_object_record",
    "hala_dense_linalg_workspace_entry_formal_object_record_map",
    "hala_dense_linalg_workspace_entry_formal_object_records",
    "hala_dense_linalg_workspace_entry_package_record",
    "hala_dense_linalg_workspace_entry_package_record_map",
    "hala_dense_linalg_workspace_entry_package_records",
    "hala_dense_linalg_workspace_route_ids",
    "hala_dense_linalg_workspace_routes",
    "hala_dense_linalg_workspace_route",
    "hala_dense_linalg_workspace_route_for_package",
    "hala_dense_linalg_workspace_route_payload_for_package",
    "hala_dense_linalg_workspace_route_payload_for_sample",
    "hala_dense_linalg_workspace_route_payload_for_target",
    "hala_dense_linalg_workspace_route_payload_map_for_sample",
    "hala_dense_linalg_workspace_route_payloads_for_sample",
    "hala_dense_linalg_workspace_routes_for_required_object",
    "hala_dense_linalg_workspace_route_for_target",
    "det",
    "inv",
    "pinv",
    "trace",
    "rank",
    "solve",
    "lstsq",
    "eig",
    "eigh",
    "eigvals",
    "eigvalsh",
    "svd",
    "qr",
    "lu",
    "cholesky",
    "ldl",
    "norm",
    "matrix_norm",
    "cond",
    "condition_number",
    "matrix_power",
    "expm",
    "powm",
    "logm",
    "sinm",
    "cosm",
    "sqrtm",
    "spectral_radius",
    "layout_descriptor",
    "matrix_property_archive",
    "result_validation_report",
    "SparseMatrix",
    "COOMatrix",
    "CSRMatrix",
    "CSCMatrix",
    "DIAMatrix",
    "DOKMatrix",
    "LILMatrix",
    "sparse",
    "speye",
    "eye_sparse",
    "spdiags",
    "diags",
    "sprand",
    "sprandn",
    "random_sparse",
    "spzeros",
    "spsolve",
    "spsolve_triangular",
    "sparse_solve_triangular",
    "splu",
    "sparse_lu",
    "spchol",
    "sparse_cholesky",
    "cg",
    "gmres",
    "bicgstab",
    "eigs",
    "eigsh",
    "svds",
    "nnz",
    "density",
    "bandwidth",
    "estimate_bandwidth",
    "issymmetric",
    "is_symmetric",
    "spy",
    "sparsity_pattern",
    "graph_laplacian",
    "workspace_budget_table",
] + list(_tensor.__all__)
