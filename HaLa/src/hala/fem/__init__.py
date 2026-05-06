"""
HaLa 有限元模块

提供基于 FEniCS 的偏微分方程求解功能。
"""

from hala.fem.core import (
    Mesh, FunctionSpace, Function,
    TrialFunction, TestFunction,
    DirichletBC, Expression,
)
from hala.fem.operators import (
    grad, div, curl, inner, dot, cross,
    dx, ds, dS,
    nabla_grad, nabla_div,
)
from hala.fem.solvers import (
    solve_pde, solve_linear, solve_nonlinear,
    LinearVariationalProblem, LinearVariationalSolver,
    NonlinearVariationalProblem, NonlinearVariationalSolver,
)
from hala.fem.meshes import (
    unit_square_mesh, unit_cube_mesh,
    rectangle_mesh, box_mesh,
    circle_mesh, sphere_mesh,
    read_mesh, write_mesh,
)
from hala.fem.postprocess import (
    plot_solution, plot_mesh,
    compute_error, compute_norm,
    interpolate, project,
)
from hala.fem.elements import (
    Element, Tri3, Tri6, Quad4, Quad8, Tet4, Hex8,
    get_element,
    gauss_1d, gauss_triangle, gauss_quad, gauss_tet, gauss_hex,
    d_matrix_plane_stress, d_matrix_plane_strain, d_matrix_3d,
    compute_b_matrix, compute_stiffness, compute_mass,
)
from hala.fem.assembly import (
    FEMesh,
    assemble_stiffness, assemble_mass, assemble_load_vector,
    DirichletBC as DirichletBC_FEM, NeumannBC,
    apply_dirichlet, apply_dirichlet_elimination, apply_neumann,
    solve_static, modal_analysis, newmark_beta,
    newton_raphson,
    recover_stress_strain, von_mises_stress,
    solve_and_postprocess,
)
from hala.fem.foundation import (
    FemAcceptanceCase,
    FemAcceptanceEvaluation,
    FemAcceptanceGate,
    FemAcceptanceReport,
    FemAssemblySolveCachePack,
    FemVariationalExecutionSnapshot,
    FemCapabilityContract,
    FemCapabilityPromotionStatus,
    FemCapabilityPromotionRule,
    FemCommitmentLevel,
    FemConstraintKind,
    FemConstraintRecord,
    FemExternalBridge,
    FemFormalAssetDescriptor,
    FemFormalAssetPack,
    FemFoundationAssetStatus,
    FemFoundationDocument,
    FemFormalObject,
    FemFoundationPacket,
    FemFoundationStageBundle,
    FemFirstUsableReadinessReport,
    FemGateDimension,
    FemGateEvaluation,
    FemInterpretationReport,
    FemPublicWorkflowEntry,
    FemPublicWorkflowRun,
    FemRegressionSamplePack,
    FemResultObjectPack,
    FemResultObjectPackSemantics,
    FemPromotionOutcome,
    FemSharedFoundationReusePoint,
    FemStage,
    FemStageDeliverable,
    FemTaskSheetEntry,
    FemTemplateAsset,
    FemVariationalFoundationPublicationGate,
    FemVariationalFormulationArchive,
    FemWeakBoundaryConfirmation,
    FemWeakFormObject,
    FemWeakFormTerm,
    FemWeakLinearity,
    FemWeakSide,
    FemWorkflowContract,
    FemWorkspaceEntry,
    HALA_FEM_FOUNDATION_PACKET,
    HALA_FEM_FOUNDATION_MANIFEST_ASSET,
    HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
    HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
    HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET,
    HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_FEM_PERFORMANCE_BASELINE_ASSET,
    HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
    HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET,
    HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET,
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET,
    HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET,
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
    HALA_FEM_FIRST_USABLE_READINESS_ASSET,
    HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
    HALA_FEM_TASK_SHEET_ASSET,
    HALA_FEM_TASK_SHEET_FILE_ASSET,
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    HALA_FEM_WORKSPACE_ENTRY_ASSET,
    HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
    HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
    hala_fem_acceptance_case_find,
    hala_fem_acceptance_report_find,
    hala_fem_acceptance_evaluation_find,
    hala_fem_load_acceptance_evaluation,
    hala_fem_acceptance_evaluations,
    hala_fem_acceptance_cases,
    hala_fem_acceptance_gate_evaluation_find,
    hala_fem_acceptance_gate_evaluations,
    hala_fem_acceptance_gate_find,
    hala_fem_acceptance_gates,
    hala_fem_acceptance_report,
    hala_fem_load_acceptance_report,
    hala_fem_assembly_solve_cache_pack_find,
    hala_fem_load_assembly_solve_cache_pack,
    hala_fem_assembly_solve_cache_packs,
    hala_fem_asset_paths,
    hala_fem_build_research_reproduction_sample,
    hala_fem_build_teaching_example_sample,
    hala_fem_capability_contract_find,
    hala_fem_capability_contracts,
    hala_fem_capability_promotion_status_find,
    hala_fem_capability_promotion_statuses,
    hala_fem_capability_promotion_rule_find,
    hala_fem_capability_promotion_rules,
    hala_fem_constraint_record_find,
    hala_fem_load_constraint_record,
    hala_fem_constraint_records,
    hala_fem_constraint_records_for_sample,
    hala_fem_diagnostic_contract,
    hala_fem_external_bridges,
    hala_fem_external_bridge_exit_plan,
    hala_fem_external_bridge_find,
    hala_fem_formal_file_asset,
    hala_fem_formal_file_asset_find,
    hala_fem_formal_file_asset_read,
    hala_fem_formal_file_asset_validate,
    hala_fem_formal_file_asset_write,
    hala_fem_formal_file_assets,
    hala_fem_foundation_asset_document,
    hala_fem_foundation_asset_document_read,
    hala_fem_foundation_asset_documents,
    hala_fem_foundation_asset_status,
    hala_fem_foundation_asset_statuses,
    hala_fem_foundation_assets_in_sync,
    hala_fem_formal_asset_descriptor_find,
    hala_fem_formal_asset_descriptors,
    hala_fem_formal_asset_catalog,
    hala_fem_formal_asset_pack_find,
    hala_fem_formal_asset_packs,
    hala_fem_formal_object_find,
    hala_fem_formal_objects,
    hala_fem_foundation_document_find,
    hala_fem_foundation_documents,
    hala_fem_foundation_freeze_ready,
    hala_fem_foundation_freeze_snapshot,
    hala_fem_load_foundation_document,
    hala_fem_foundation_stage_bundle,
    hala_fem_foundation_stage_bundle_find,
    hala_fem_foundation_stage_bundles,
    hala_fem_load_foundation_stage_bundle,
    hala_fem_first_usable_readiness_report,
    hala_fem_first_usable_readiness_report_find,
    hala_fem_first_usable_readiness_reports,
    hala_fem_load_first_usable_readiness_report,
    hala_fem_load_formal_asset,
    hala_fem_load_formal_asset_for_deliverable,
    hala_fem_load_stage_deliverable_asset,
    hala_fem_load_foundation_manifest,
    hala_fem_load_task_sheet,
    hala_fem_load_task_sheet_entry,
    hala_fem_load_workspace_entry,
    hala_fem_validate_formal_asset,
    hala_fem_foundation_manifest,
    hala_fem_foundation_packet,
    hala_fem_hardware_evaluation_lanes,
    hala_fem_hardware_promotion_plan,
    hala_fem_integration_targets,
    hala_fem_internal_validation_capabilities,
    hala_fem_interpretation_report_find,
    hala_fem_load_interpretation_report,
    hala_fem_interpretation_reports,
    hala_fem_make_constraint_record,
    hala_fem_make_interpretation_report,
    hala_fem_make_rectangular_tri_mesh,
    hala_fem_make_variational_archive,
    hala_fem_make_weak_form_object,
    hala_fem_execute_variational_reference_case,
    hala_fem_confirm_weak_boundaries,
    hala_fem_execute_public_workflow,
    hala_fem_pack_to_json,
    hala_fem_pack_to_jsonl,
    hala_fem_performance_baseline,
    hala_fem_public_workflow_entries,
    hala_fem_public_workflow_entry_find,
    hala_fem_load_public_workflow_entry,
    hala_fem_public_workflow_ready_for_first_usable,
    hala_fem_public_workflow_guide,
    hala_fem_public_capabilities,
    hala_fem_reference_profiles,
    hala_fem_reference_workflow_guide,
    hala_fem_resource_root,
    hala_fem_regression_sample_pack_find,
    hala_fem_load_regression_sample_pack,
    hala_fem_regression_sample_packs,
    hala_fem_result_object_pack_find,
    hala_fem_load_result_object_pack,
    hala_fem_result_object_pack_semantic_evaluations,
    hala_fem_result_object_pack_semantics_find,
    hala_fem_result_object_packs,
    hala_fem_validate_result_object_pack_semantics,
    hala_fem_runtime_alignment,
    hala_fem_shared_foundation_reuse_point_find,
    hala_fem_shared_foundation_reuse_points,
    hala_fem_list_formal_assets,
    hala_fem_stage_deliverable_asset_descriptor_find,
    hala_fem_stage_deliverable_find,
    hala_fem_stage_deliverables,
    hala_fem_task_sheet_find,
    hala_fem_task_sheet,
    hala_fem_template_asset_find,
    hala_fem_template_assets,
    hala_fem_load_variational_formulation_archive,
    hala_fem_validate_variational_foundation_publication_gate,
    hala_fem_variational_foundation_publication_gate_find,
    hala_fem_variational_foundation_publication_gates,
    hala_fem_variational_formulation_archive_find,
    hala_fem_variational_formulation_archives,
    hala_fem_weak_boundaries_confirmed,
    hala_fem_load_weak_form_object,
    hala_fem_weak_form_object_find,
    hala_fem_weak_form_objects,
    hala_fem_workflow_contract_find,
    hala_fem_workflow_contracts,
    hala_fem_write_asset,
    hala_fem_write_foundation_assets,
    hala_fem_workspace_entry,
    hala_fem_workspace_entries,
    hala_fem_workspace_entry_find,
)

__all__ = [
    # 核心类
    "Mesh", "FunctionSpace", "Function",
    "TrialFunction", "TestFunction",
    "DirichletBC", "Expression",

    # 微分算子
    "grad", "div", "curl", "inner", "dot", "cross",
    "dx", "ds", "dS",
    "nabla_grad", "nabla_div",

    # 求解器
    "solve_pde", "solve_linear", "solve_nonlinear",
    "LinearVariationalProblem", "LinearVariationalSolver",
    "NonlinearVariationalProblem", "NonlinearVariationalSolver",

    # 网格生成
    "unit_square_mesh", "unit_cube_mesh",
    "rectangle_mesh", "box_mesh",
    "circle_mesh", "sphere_mesh",
    "read_mesh", "write_mesh",

    # 后处理
    "plot_solution", "plot_mesh",
    "compute_error", "compute_norm",
    "interpolate", "project",

    # 单元库
    "Element", "Tri3", "Tri6", "Quad4", "Quad8", "Tet4", "Hex8",
    "get_element",
    "gauss_1d", "gauss_triangle", "gauss_quad", "gauss_tet", "gauss_hex",
    "d_matrix_plane_stress", "d_matrix_plane_strain", "d_matrix_3d",
    "compute_b_matrix", "compute_stiffness", "compute_mass",

    # 组装与求解
    "FEMesh",
    "assemble_stiffness", "assemble_mass", "assemble_load_vector",
    "DirichletBC_FEM", "NeumannBC",
    "apply_dirichlet", "apply_dirichlet_elimination", "apply_neumann",
    "solve_static", "modal_analysis", "newmark_beta",
    "newton_raphson",
    "recover_stress_strain", "von_mises_stress",
    "solve_and_postprocess",

    # foundation freeze
    "FemAcceptanceCase",
    "FemAcceptanceEvaluation",
    "FemAcceptanceGate",
    "FemAcceptanceReport",
    "FemAssemblySolveCachePack",
    "FemVariationalExecutionSnapshot",
    "FemCapabilityContract",
    "FemCapabilityPromotionStatus",
    "FemCapabilityPromotionRule",
    "FemCommitmentLevel",
    "FemConstraintKind",
    "FemConstraintRecord",
    "FemExternalBridge",
    "FemFormalAssetDescriptor",
    "FemFormalAssetPack",
    "FemFoundationAssetStatus",
    "FemFoundationDocument",
    "FemFormalObject",
    "FemFoundationPacket",
    "FemFoundationStageBundle",
    "FemFirstUsableReadinessReport",
    "FemGateDimension",
    "FemGateEvaluation",
    "FemInterpretationReport",
    "FemPublicWorkflowEntry",
    "FemPublicWorkflowRun",
    "FemPromotionOutcome",
    "FemRegressionSamplePack",
    "FemResultObjectPack",
    "FemResultObjectPackSemantics",
    "FemSharedFoundationReusePoint",
    "FemStage",
    "FemStageDeliverable",
    "FemTaskSheetEntry",
    "FemTemplateAsset",
    "FemVariationalFoundationPublicationGate",
    "FemWeakBoundaryConfirmation",
    "FemVariationalFormulationArchive",
    "FemWeakFormObject",
    "FemWeakFormTerm",
    "FemWeakLinearity",
    "FemWeakSide",
    "FemWorkflowContract",
    "FemWorkspaceEntry",
    "HALA_FEM_FOUNDATION_PACKET",
    "HALA_FEM_FOUNDATION_MANIFEST_ASSET",
    "HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET",
    "HALA_FEM_FOUNDATION_VERSION_SEMANTICS",
    "HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET",
    "HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET",
    "HALA_FEM_PERFORMANCE_BASELINE_ASSET",
    "HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET",
    "HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET",
    "HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET",
    "HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET",
    "HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET",
    "HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET",
    "HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET",
    "HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET",
    "HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET",
    "HALA_FEM_FIRST_USABLE_READINESS_ASSET",
    "HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET",
    "HALA_FEM_TASK_SHEET_ASSET",
    "HALA_FEM_TASK_SHEET_FILE_ASSET",
    "HALA_FEM_VARIATIONAL_SCHEMA_VERSION",
    "HALA_FEM_VARIATIONAL_VERSION_TAG",
    "HALA_FEM_WORKSPACE_ENTRY_ASSET",
    "HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET",
    "HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET",
    "hala_fem_acceptance_case_find",
    "hala_fem_acceptance_report_find",
    "hala_fem_acceptance_evaluation_find",
    "hala_fem_load_acceptance_evaluation",
    "hala_fem_acceptance_evaluations",
    "hala_fem_acceptance_cases",
    "hala_fem_acceptance_gate_evaluation_find",
    "hala_fem_acceptance_gate_evaluations",
    "hala_fem_acceptance_gate_find",
    "hala_fem_acceptance_gates",
    "hala_fem_acceptance_report",
    "hala_fem_load_acceptance_report",
    "hala_fem_assembly_solve_cache_pack_find",
    "hala_fem_load_assembly_solve_cache_pack",
    "hala_fem_assembly_solve_cache_packs",
    "hala_fem_asset_paths",
    "hala_fem_build_research_reproduction_sample",
    "hala_fem_build_teaching_example_sample",
    "hala_fem_capability_contract_find",
    "hala_fem_capability_contracts",
    "hala_fem_capability_promotion_status_find",
    "hala_fem_capability_promotion_statuses",
    "hala_fem_capability_promotion_rule_find",
    "hala_fem_capability_promotion_rules",
    "hala_fem_constraint_record_find",
    "hala_fem_load_constraint_record",
    "hala_fem_constraint_records",
    "hala_fem_constraint_records_for_sample",
    "hala_fem_diagnostic_contract",
    "hala_fem_external_bridges",
    "hala_fem_external_bridge_exit_plan",
    "hala_fem_external_bridge_find",
    "hala_fem_formal_file_asset",
    "hala_fem_formal_file_asset_find",
    "hala_fem_formal_file_asset_read",
    "hala_fem_formal_file_asset_validate",
    "hala_fem_formal_file_asset_write",
    "hala_fem_formal_file_assets",
    "hala_fem_foundation_asset_document",
    "hala_fem_foundation_asset_document_read",
    "hala_fem_foundation_asset_documents",
    "hala_fem_foundation_asset_status",
    "hala_fem_foundation_asset_statuses",
    "hala_fem_foundation_assets_in_sync",
    "hala_fem_formal_asset_descriptor_find",
    "hala_fem_formal_asset_descriptors",
    "hala_fem_formal_asset_catalog",
    "hala_fem_formal_asset_pack_find",
    "hala_fem_formal_asset_packs",
    "hala_fem_formal_object_find",
    "hala_fem_formal_objects",
    "hala_fem_foundation_document_find",
    "hala_fem_foundation_documents",
    "hala_fem_foundation_freeze_ready",
    "hala_fem_foundation_freeze_snapshot",
    "hala_fem_load_foundation_document",
    "hala_fem_foundation_stage_bundle",
    "hala_fem_foundation_stage_bundle_find",
    "hala_fem_foundation_stage_bundles",
    "hala_fem_load_foundation_stage_bundle",
    "hala_fem_first_usable_readiness_report",
    "hala_fem_first_usable_readiness_report_find",
    "hala_fem_first_usable_readiness_reports",
    "hala_fem_load_first_usable_readiness_report",
    "hala_fem_load_formal_asset",
    "hala_fem_load_formal_asset_for_deliverable",
    "hala_fem_load_stage_deliverable_asset",
    "hala_fem_load_foundation_manifest",
    "hala_fem_load_task_sheet",
    "hala_fem_load_task_sheet_entry",
    "hala_fem_load_workspace_entry",
    "hala_fem_validate_formal_asset",
    "hala_fem_foundation_manifest",
    "hala_fem_foundation_packet",
    "hala_fem_hardware_evaluation_lanes",
    "hala_fem_hardware_promotion_plan",
    "hala_fem_integration_targets",
    "hala_fem_internal_validation_capabilities",
    "hala_fem_interpretation_report_find",
    "hala_fem_load_interpretation_report",
    "hala_fem_interpretation_reports",
    "hala_fem_make_constraint_record",
    "hala_fem_make_interpretation_report",
    "hala_fem_make_rectangular_tri_mesh",
    "hala_fem_make_variational_archive",
    "hala_fem_make_weak_form_object",
    "hala_fem_execute_variational_reference_case",
    "hala_fem_confirm_weak_boundaries",
    "hala_fem_execute_public_workflow",
    "hala_fem_pack_to_json",
    "hala_fem_pack_to_jsonl",
    "hala_fem_performance_baseline",
    "hala_fem_public_workflow_entries",
    "hala_fem_public_workflow_entry_find",
    "hala_fem_load_public_workflow_entry",
    "hala_fem_public_workflow_ready_for_first_usable",
    "hala_fem_public_workflow_guide",
    "hala_fem_public_capabilities",
    "hala_fem_reference_profiles",
    "hala_fem_reference_workflow_guide",
    "hala_fem_resource_root",
    "hala_fem_regression_sample_pack_find",
    "hala_fem_load_regression_sample_pack",
    "hala_fem_regression_sample_packs",
    "hala_fem_result_object_pack_find",
    "hala_fem_load_result_object_pack",
    "hala_fem_result_object_pack_semantic_evaluations",
    "hala_fem_result_object_pack_semantics_find",
    "hala_fem_result_object_packs",
    "hala_fem_validate_result_object_pack_semantics",
    "hala_fem_runtime_alignment",
    "hala_fem_shared_foundation_reuse_point_find",
    "hala_fem_shared_foundation_reuse_points",
    "hala_fem_list_formal_assets",
    "hala_fem_stage_deliverable_asset_descriptor_find",
    "hala_fem_stage_deliverable_find",
    "hala_fem_stage_deliverables",
    "hala_fem_task_sheet_find",
    "hala_fem_task_sheet",
    "hala_fem_template_asset_find",
    "hala_fem_template_assets",
    "hala_fem_load_variational_formulation_archive",
    "hala_fem_validate_variational_foundation_publication_gate",
    "hala_fem_variational_foundation_publication_gate_find",
    "hala_fem_variational_foundation_publication_gates",
    "hala_fem_variational_formulation_archive_find",
    "hala_fem_variational_formulation_archives",
    "hala_fem_weak_boundaries_confirmed",
    "hala_fem_load_weak_form_object",
    "hala_fem_weak_form_object_find",
    "hala_fem_weak_form_objects",
    "hala_fem_workflow_contract_find",
    "hala_fem_workflow_contracts",
    "hala_fem_write_asset",
    "hala_fem_write_foundation_assets",
    "hala_fem_workspace_entry",
    "hala_fem_workspace_entries",
    "hala_fem_workspace_entry_find",
]

# ============================================================================
# C-acceleration wrappers
#
# Thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
# ============================================================================

try:
    import ctypes as _ctypes
    import numpy as _np
    from hala._c_bridge import _get_lib

    class _HalaSparseCSR(_ctypes.Structure):
        _fields_ = [
            ("rows", _ctypes.c_int),
            ("cols", _ctypes.c_int),
            ("nnz", _ctypes.c_int),
            ("row_ptr", _ctypes.POINTER(_ctypes.c_int)),
            ("col_idx", _ctypes.POINTER(_ctypes.c_int)),
            ("vals", _ctypes.POINTER(_ctypes.c_double)),
        ]

    def _get_c_lib():
        try:
            return _get_lib()
        except Exception:
            return None

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)
    _c_int_p = _ctypes.POINTER(_ctypes.c_int)

    def _configure_c_fem_api(lib):
        required_symbols = (
            "hala_fem_apply_dirichlet",
            "hala_fem_solve_cg",
            "hala_fem_von_mises",
        )
        if lib is None:
            return False
        if getattr(lib, "_hala_fem_ctypes_configured", False):
            return True
        if not all(hasattr(lib, symbol) for symbol in required_symbols):
            return False
        lib.hala_fem_apply_dirichlet.argtypes = [
            _ctypes.POINTER(_HalaSparseCSR),
            _c_double_p,
            _c_int_p,
            _c_double_p,
            _ctypes.c_int,
        ]
        lib.hala_fem_apply_dirichlet.restype = None
        lib.hala_fem_solve_cg.argtypes = [
            _ctypes.POINTER(_HalaSparseCSR),
            _c_double_p,
            _c_double_p,
            _ctypes.c_int,
            _ctypes.c_double,
            _ctypes.c_int,
        ]
        lib.hala_fem_solve_cg.restype = _ctypes.c_int
        lib.hala_fem_von_mises.argtypes = [
            _c_double_p,
            _ctypes.c_int,
            _c_double_p,
        ]
        lib.hala_fem_von_mises.restype = None
        lib._hala_fem_ctypes_configured = True
        return True

    def _looks_like_dirichlet_bc_collection(value):
        if value is None:
            return False
        if hasattr(value, "node") and hasattr(value, "dof"):
            return True
        if not isinstance(value, (list, tuple)):
            return False
        if not value:
            return True
        first = value[0]
        return hasattr(first, "node") and hasattr(first, "dof")

    def _normalise_bc_collection(value):
        if value is None:
            return []
        if isinstance(value, (list, tuple)):
            return list(value)
        return [value]

    def _normalise_linear_system_bcs(bc_nodes, bc_values):
        if bc_nodes is None:
            return None, None
        nodes = _np.ascontiguousarray(_np.asarray(bc_nodes, dtype=_np.int32).reshape(-1))
        if bc_values is None:
            values = _np.zeros(nodes.shape[0], dtype=_np.float64)
        else:
            values = _np.ascontiguousarray(_np.asarray(bc_values, dtype=_np.float64).reshape(-1))
            if values.shape[0] != nodes.shape[0]:
                raise ValueError("bc_nodes and bc_values must have the same length")
        return nodes, values

    def _dirichlet_bcs_to_system_arrays(dirichlet_bcs, ndim):
        bcs = _normalise_bc_collection(dirichlet_bcs)
        if not bcs:
            return (
                _np.empty(0, dtype=_np.int32),
                _np.empty(0, dtype=_np.float64),
            )
        bc_nodes = _np.empty(len(bcs), dtype=_np.int32)
        bc_values = _np.empty(len(bcs), dtype=_np.float64)
        for index, bc in enumerate(bcs):
            bc_nodes[index] = int(ndim * int(bc.node) + int(bc.dof))
            bc_values[index] = float(bc.value)
        return (
            _np.ascontiguousarray(bc_nodes),
            _np.ascontiguousarray(bc_values),
        )

    def _materialise_dense_matrix(matrix):
        if hasattr(matrix, "toarray"):
            return _np.asarray(matrix.toarray(), dtype=_np.float64)
        return _np.asarray(matrix, dtype=_np.float64)

    def _dense_to_csr_arrays(matrix):
        dense = _materialise_dense_matrix(matrix)
        if dense.ndim != 2:
            raise ValueError("expected a 2-D matrix")
        rows, cols = dense.shape
        row_ptr = [0]
        col_idx = []
        vals = []
        for row in range(rows):
            for col in range(cols):
                value = float(dense[row, col])
                if value != 0.0 or row == col:
                    col_idx.append(col)
                    vals.append(value)
            row_ptr.append(len(col_idx))
        return (
            _np.ascontiguousarray(_np.asarray(row_ptr, dtype=_np.int32)),
            _np.ascontiguousarray(_np.asarray(col_idx, dtype=_np.int32)),
            _np.ascontiguousarray(_np.asarray(vals, dtype=_np.float64)),
            (rows, cols),
        )

    def _csr_has_diagonal(row_ptr, col_idx, diagonal_index):
        start = int(row_ptr[diagonal_index])
        end = int(row_ptr[diagonal_index + 1])
        return bool(_np.any(col_idx[start:end] == diagonal_index))

    def _extract_csr_arrays(matrix, *, required_diagonals=None):
        row_ptr = None
        col_idx = None
        vals = None
        shape = getattr(matrix, "shape", None)

        if hasattr(matrix, "row_ptr") and hasattr(matrix, "col_idx") and hasattr(matrix, "vals"):
            row_ptr = _np.asarray(matrix.row_ptr, dtype=_np.int32).reshape(-1)
            col_idx = _np.asarray(matrix.col_idx, dtype=_np.int32).reshape(-1)
            vals = _np.asarray(matrix.vals, dtype=_np.float64).reshape(-1)
        elif hasattr(matrix, "indptr") and hasattr(matrix, "indices") and hasattr(matrix, "data"):
            row_ptr = _np.asarray(matrix.indptr, dtype=_np.int32).reshape(-1)
            col_idx = _np.asarray(matrix.indices, dtype=_np.int32).reshape(-1)
            vals = _np.asarray(matrix.data, dtype=_np.float64).reshape(-1)
        elif hasattr(matrix, "tocsr"):
            return _extract_csr_arrays(
                matrix.tocsr(),
                required_diagonals=required_diagonals,
            )
        else:
            return _dense_to_csr_arrays(matrix)

        if shape is None:
            rows = int(row_ptr.shape[0] - 1)
            cols = rows
        else:
            rows = int(shape[0])
            cols = int(shape[1])

        if required_diagonals:
            for diagonal_index in required_diagonals:
                if diagonal_index < 0 or diagonal_index >= rows:
                    raise ValueError("Dirichlet DOF is outside the matrix bounds")
                if not _csr_has_diagonal(row_ptr, col_idx, diagonal_index):
                    return _dense_to_csr_arrays(matrix)

        return (
            _np.ascontiguousarray(row_ptr),
            _np.ascontiguousarray(col_idx),
            _np.ascontiguousarray(vals),
            (rows, cols),
        )

    def _solve_linear_system_python(K_data, F_data, bc_nodes=None, bc_values=None):
        K = _materialise_dense_matrix(K_data)
        F = _np.ascontiguousarray(_np.asarray(F_data, dtype=_np.float64).reshape(-1))
        if K.ndim != 2 or K.shape[0] != K.shape[1]:
            raise ValueError("K_data must be a square matrix")
        if K.shape[0] != F.shape[0]:
            raise ValueError("F_data length must match the matrix dimension")

        bc_nodes, bc_values = _normalise_linear_system_bcs(bc_nodes, bc_values)
        if bc_nodes is None or bc_nodes.size == 0:
            return _np.linalg.solve(K, F)

        fixed = _np.asarray(bc_nodes, dtype=_np.int32)
        prescribed = _np.asarray(bc_values, dtype=_np.float64)
        n = K.shape[0]
        free_mask = _np.ones(n, dtype=bool)
        free_mask[fixed] = False
        free = _np.nonzero(free_mask)[0]
        solution = _np.zeros(n, dtype=_np.float64)
        solution[fixed] = prescribed
        if free.size:
            rhs = F[free] - K[_np.ix_(free, fixed)] @ prescribed
            system = K[_np.ix_(free, free)]
            solution[free] = _np.linalg.solve(system, rhs)
        return solution

    def _solve_linear_system_c(
        lib,
        K_data,
        F_data,
        bc_nodes=None,
        bc_values=None,
        *,
        tol=1e-8,
        max_iter=10000,
    ):
        if not _configure_c_fem_api(lib):
            return None

        bc_nodes, bc_values = _normalise_linear_system_bcs(bc_nodes, bc_values)
        required_diagonals = () if bc_nodes is None else tuple(int(item) for item in bc_nodes)
        try:
            row_ptr, col_idx, vals, shape = _extract_csr_arrays(
                K_data,
                required_diagonals=required_diagonals,
            )
        except Exception:
            return None

        rows, cols = shape
        rhs = _np.ascontiguousarray(_np.asarray(F_data, dtype=_np.float64).reshape(-1))
        if rows != cols or rhs.shape[0] != rows:
            return None

        row_ptr = _np.ascontiguousarray(row_ptr.astype(_np.int32, copy=False))
        col_idx = _np.ascontiguousarray(col_idx.astype(_np.int32, copy=False))
        vals = _np.ascontiguousarray(vals.astype(_np.float64, copy=True))
        rhs = _np.ascontiguousarray(rhs.astype(_np.float64, copy=True))
        solution = _np.zeros(rows, dtype=_np.float64)

        csr = _HalaSparseCSR(
            rows=int(rows),
            cols=int(cols),
            nnz=int(vals.shape[0]),
            row_ptr=row_ptr.ctypes.data_as(_c_int_p),
            col_idx=col_idx.ctypes.data_as(_c_int_p),
            vals=vals.ctypes.data_as(_c_double_p),
        )

        if bc_nodes is not None and bc_nodes.size > 0:
            lib.hala_fem_apply_dirichlet(
                _ctypes.byref(csr),
                rhs.ctypes.data_as(_c_double_p),
                bc_nodes.ctypes.data_as(_c_int_p),
                bc_values.ctypes.data_as(_c_double_p),
                _ctypes.c_int(int(bc_nodes.shape[0])),
            )

        iterations = lib.hala_fem_solve_cg(
            _ctypes.byref(csr),
            rhs.ctypes.data_as(_c_double_p),
            solution.ctypes.data_as(_c_double_p),
            _ctypes.c_int(int(rows)),
            _ctypes.c_double(float(tol)),
            _ctypes.c_int(int(max_iter)),
        )
        if int(iterations) < 0 or not _np.all(_np.isfinite(solution)):
            return None
        return solution

    def _solve_static_via_native_api(
        mesh,
        D,
        dirichlet_bcs,
        *,
        neumann_bcs=None,
        body_force=None,
        thickness=1.0,
        tol=1e-8,
        max_iter=10000,
    ):
        K = assemble_stiffness(mesh, D, thickness)
        F = assemble_load_vector(mesh, body_force, thickness=thickness)
        if neumann_bcs:
            F = apply_neumann(F, _normalise_bc_collection(neumann_bcs), mesh.n_dim)

        bc_nodes, bc_values = _dirichlet_bcs_to_system_arrays(dirichlet_bcs, mesh.n_dim)
        solution = _solve_linear_system_c(
            _get_c_lib(),
            K,
            F,
            bc_nodes,
            bc_values,
            tol=tol,
            max_iter=max_iter,
        )
        if solution is None:
            return None

        displacements = solution.reshape(mesh.n_nodes, mesh.n_dim)
        reactions = K @ solution - F
        return {
            "displacements": displacements,
            "reaction_forces": reactions,
        }

    # ── C-accelerated: solve_static ────────────────────────────────────────
    _py_solve_static = solve_static

    def _c_solve_static(*args, **kwargs):
        """
        Static FEM solve with an optional native CSR fast-path.

        Supports both surfaces:
        1. ``solve_static(mesh, D, dirichlet_bcs, neumann_bcs=None, ...)``
        2. ``solve_static(mesh, K, F, bc_nodes=..., bc_values=...)``
        """
        tol = float(kwargs.pop("tol", 1e-8))
        max_iter = int(kwargs.pop("max_iter", 10000))

        if "dirichlet_bcs" in kwargs or (
            len(args) >= 3 and _looks_like_dirichlet_bc_collection(args[2])
        ) or any(name in kwargs for name in ("neumann_bcs", "body_force", "thickness")):
            if len(args) >= 3:
                mesh = args[0]
                D = args[1]
                dirichlet_bcs = args[2]
            else:
                mesh = kwargs.pop("mesh")
                D = kwargs.pop("D")
                dirichlet_bcs = kwargs.pop("dirichlet_bcs")
            neumann_bcs = kwargs.pop("neumann_bcs", args[3] if len(args) > 3 else None)
            body_force = kwargs.pop("body_force", args[4] if len(args) > 4 else None)
            thickness = float(kwargs.pop("thickness", args[5] if len(args) > 5 else 1.0))
            if kwargs:
                return _py_solve_static(
                    mesh,
                    D,
                    dirichlet_bcs,
                    neumann_bcs=neumann_bcs,
                    body_force=body_force,
                    thickness=thickness,
                )
            native_result = _solve_static_via_native_api(
                mesh,
                D,
                dirichlet_bcs,
                neumann_bcs=neumann_bcs,
                body_force=body_force,
                thickness=thickness,
                tol=tol,
                max_iter=max_iter,
            )
            if native_result is not None:
                return native_result
            return _py_solve_static(
                mesh,
                D,
                dirichlet_bcs,
                neumann_bcs=neumann_bcs,
                body_force=body_force,
                thickness=thickness,
            )

        if len(args) < 3:
            raise TypeError("solve_static requires at least three positional arguments")

        K_data = args[1]
        F_data = args[2]
        bc_nodes = kwargs.pop("bc_nodes", args[3] if len(args) > 3 else None)
        bc_values = kwargs.pop("bc_values", args[4] if len(args) > 4 else None)
        if kwargs:
            raise TypeError(
                f"unexpected keyword arguments for linear-system solve: {', '.join(sorted(kwargs))}"
            )

        native_solution = _solve_linear_system_c(
            _get_c_lib(),
            K_data,
            F_data,
            bc_nodes,
            bc_values,
            tol=tol,
            max_iter=max_iter,
        )
        if native_solution is not None:
            return native_solution
        return _solve_linear_system_python(K_data, F_data, bc_nodes, bc_values)

    solve_static = _c_solve_static

    # ── C-accelerated: von_mises_stress ────────────────────────────────────
    _py_von_mises_stress = von_mises_stress

    def _c_von_mises_stress(stress, n_elems=None):
        """Von Mises stress with optional C fast-path."""
        lib = _get_c_lib()
        if _configure_c_fem_api(lib):
            try:
                stress_arr = _np.ascontiguousarray(stress, dtype=_np.float64)
                if n_elems is None:
                    n_elems = len(stress_arr) // 3
                vm_out = _np.empty(n_elems, dtype=_np.float64)
                lib.hala_fem_von_mises(
                    stress_arr.ctypes.data_as(_c_double_p),
                    _ctypes.c_int(n_elems),
                    vm_out.ctypes.data_as(_c_double_p),
                )
                return vm_out
            except Exception:
                pass
        return _py_von_mises_stress(stress, n_elems)

    von_mises_stress = _c_von_mises_stress

except Exception:
    pass
