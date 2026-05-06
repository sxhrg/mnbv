#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_fem_variational_freeze.h"
#include "../../include/hala_memory.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef HALA_WINDOWS
#include <direct.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

#define HALA_FEM_ARRAY_COUNT(values) (sizeof(values) / sizeof((values)[0]))
#define HALA_FEM_STATUS_CSV_CAPACITY 2048u

typedef struct {
    hala_fem_capability_promotion_status_t status;
    char missing_evidence_assets_csv[HALA_FEM_STATUS_CSV_CAPACITY];
    char blocking_bridge_ids_csv[HALA_FEM_STATUS_CSV_CAPACITY];
    char blocking_reasons_csv[HALA_FEM_STATUS_CSV_CAPACITY];
} hala_fem__capability_promotion_status_storage_t;

typedef struct {
    hala_fem_first_usable_readiness_report_t report;
    char pending_promotion_capability_ids_csv[HALA_FEM_STATUS_CSV_CAPACITY];
    char blocking_bridge_ids_csv[HALA_FEM_STATUS_CSV_CAPACITY];
    char blocking_reasons_csv[HALA_FEM_STATUS_CSV_CAPACITY];
} hala_fem__first_usable_readiness_storage_t;

typedef struct {
    hala_fem_foundation_stage_bundle_t bundle;
} hala_fem__foundation_stage_bundle_storage_t;

#include "hala_fem_variational_freeze_assets.inc"
#include "hala_fem_variational_first_usable_readiness.inc"

static const char* const g_hala_fem_public_capabilities[] = {
    "formal_weak_form_object",
    "formal_variational_formulation_archive",
    "formal_constraint_record",
    "formal_interpretation_report",
    "formal_variational_task_sheet",
    "formal_asset_pack_contracts",
    "foundation_acceptance_report",
    "foundation_stage_deliverables",
    "formal_variational_workspace_entry",
    "workflow_pde_modeling_and_weak_boundary_confirmation",
    "workflow_geometry_mesh_and_material_asset_loading",
    "workflow_discretization_strategy_and_solver_configuration",
    "public_teaching_example_template",
    "public_research_reproduction_template",
    "stable_json_asset_import_export"
};

static const char* const g_hala_fem_internal_validation_capabilities[] = {
    "comsol_workflow_migration_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold",
    "avx2_element_integration_batch_evaluation",
    "avx512_assembly_and_sparse_solver_evaluation",
    "cuda_element_integration_and_postprocess_evaluation",
    "external_bridge_exit_plan"
};

static const char* const g_hala_fem_runtime_alignment[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const hala_fem_shared_foundation_reuse_point_t g_hala_fem_shared_foundation_reuse_points[] = {
    {
        "shared_runtime_error_model",
        "unified_runtime_and_error_model",
        "runtime.error_model",
        "error_model",
        "reuse the shared runtime error envelope for weak-form parsing, assembly validation, and result-package publication",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "shared_runtime_error_model,formal_object_contract",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "shared_runtime_diagnostic_tags",
        "unified_runtime_and_error_model",
        "runtime.diagnostic_tags",
        "diagnostic_tags",
        "reuse the shared diagnostic taxonomy for weak boundary confirmation, solver stability, and interpretation report wording",
        "weak_form_object,constraint_record,interpretation_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "shared_runtime_error_model,shared_diagnostic_tags",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "shared_memory_object_pool",
        "unified_memory_allocator_and_object_pool",
        "memory.object_pool",
        "allocation",
        "reuse the shared object-pool policy for transient assembly buffers and solver-cache lifetimes instead of a private FEM cache model",
        "variational_formulation_archive,constraint_record,interpretation_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "shared_object_pool,assembly_cache_reuse",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "shared_tensor_sparse_container",
        "array_tensor_and_sparse_container",
        "array.tensor_sparse_container",
        "tensor_sparse_container",
        "reuse the shared tensor and sparse-container contract for coefficient fields, local matrices, and result/cache payload transport",
        "weak_form_object,variational_formulation_archive,interpretation_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "tensor_sparse_container,formal_asset_pack",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "shared_numeric_special_function_core",
        "numeric_and_special_function_core",
        "numeric.special_function_core",
        "numeric_kernel",
        "reuse the shared numeric kernel path for quadrature evaluation, basis-related coefficients, and postprocess reference checks",
        "weak_form_object,variational_formulation_archive,interpretation_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "numeric_special_function_core,reference_check",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const char* const g_hala_fem_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* const g_hala_fem_reference_profiles[] = {
    "comsol_multiphysics_workflow_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold"
};

static const char* const g_hala_fem_hardware_lanes[] = {
    "python_dense_reference",
    "avx2_element_integration_batch",
    "avx512_assembly_sparse_batch",
    "cuda_element_integration_postprocess"
};

static const hala_fem_formal_object_t g_hala_fem_formal_objects[] = {
    {
        "weak_form_object",
        "Weak Form Object",
        "pde_fem_result_object_pack/weak_form_object",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        "variational_formulation_archive",
        "Variational Formulation Archive",
        "assembly_and_solver_cache_pack/variational_formulation_archive",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        "constraint_record",
        "Constraint Record",
        "pde_fem_result_object_pack/constraint_record",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_modeling_and_weak_boundary_confirmation,discretization_strategy_and_solver_configuration",
        "desktop_shell.workspace,task_scheduler,project_space"
    },
    {
        "interpretation_report",
        "Interpretation Report",
        "pde_fem_result_object_pack/interpretation_report",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "discretization_strategy_and_solver_configuration,teaching_example_delivery,mesh_and_element_management_research_reproduction",
        "desktop_shell.workspace,task_scheduler,project_space"
    }
};

static const hala_fem_formal_asset_pack_t g_hala_fem_formal_asset_packs[] = {
    {
        "pde_fem_result_object_pack",
        "pde_fem_result_object_pack",
        "weak_form_object,constraint_record,interpretation_report,result_object_pack",
        "pde_modeling_and_weak_boundary_confirmation,discretization_strategy_and_solver_configuration",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "assembly_and_solver_cache_pack",
        "assembly_and_solver_cache_pack",
        "variational_formulation_archive,assembly_solve_cache_pack",
        "geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "multiphysics_regression_sample_pack",
        "multiphysics_regression_sample_pack",
        "variational_sample_pack/teaching_example,variational_sample_pack/research_reproduction,acceptance_report",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const char* const g_hala_fem_pde_fem_result_object_pack_members[] = {
    "pde_fem_result_object_pack/weak_form_object",
    "pde_fem_result_object_pack/constraint_record",
    "pde_fem_result_object_pack/interpretation_report",
    "pde_fem_result_object_pack/result_object_pack"
};

static const char* const g_hala_fem_assembly_and_solver_cache_pack_members[] = {
    "assembly_and_solver_cache_pack/variational_formulation_archive",
    "assembly_and_solver_cache_pack/assembly_solve_cache_pack"
};

static const char* const g_hala_fem_multiphysics_regression_sample_pack_members[] = {
    "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
    "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
    "multiphysics_regression_sample_pack/acceptance_report"
};

static const hala_fem_workflow_contract_t g_hala_fem_workflows[] = {
    {
        "pde_modeling_and_weak_boundary_confirmation",
        "PDE Modeling And Weak Boundary Confirmation",
        "weak_form_object,constraint_record,variational_formulation_archive",
        "weak_form_object,constraint_record,variational_formulation_archive",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "geometry_mesh_and_material_asset_loading",
        "Geometry Mesh And Material Asset Loading",
        "weak_form_object,variational_formulation_archive",
        "variational_formulation_archive",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    },
    {
        "discretization_strategy_and_solver_configuration",
        "Discretization Strategy And Solver Configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "interpretation_report,result_object_pack,assembly_solve_cache_pack,workspace_entry",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    }
};

static const hala_fem_acceptance_gate_t g_hala_fem_acceptance_gates[] = {
    {
        "formal_object_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "formal_object_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        "pde_fem_result_object_pack/weak_form_object,assembly_and_solver_cache_pack/variational_formulation_archive,pde_fem_result_object_pack/constraint_record,pde_fem_result_object_pack/interpretation_report"
    },
    {
        "workflow_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "workflow_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration"
    },
    {
        "public_task_sheet_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "public_task_sheet_ratio",
        ">=",
        1.0,
        "ratio",
        "rsrc/hala-fem/assets/variational_task_sheet.jsonl"
    },
    {
        "public_acceptance_case_pass",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "public_acceptance_case_pass_ratio",
        ">=",
        1.0,
        "ratio",
        "multiphysics_regression_sample_pack/acceptance_report"
    },
    {
        "solver_residual",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "solver_residual_ratio",
        "<=",
        1.0e-9,
        "ratio",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack"
    },
    {
        "reference_error",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "reference_error_ratio",
        "<=",
        1.0e-10,
        "ratio",
        "pde_fem_result_object_pack/interpretation_report"
    },
    {
        "condition_estimate",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "condition_estimate",
        "<=",
        1.0e10,
        "condition_number",
        "pde_fem_result_object_pack/interpretation_report"
    },
    {
        "peak_storage_bytes_per_dof",
        HALA_FEM_GATE_PERFORMANCE_CEILING,
        "peak_storage_bytes_per_dof",
        "<=",
        32768.0,
        "bytes_per_dof",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack"
    }
};

static const hala_fem_template_asset_t g_hala_fem_template_assets[] = {
    {
        "variational_teaching_example",
        "weak_form_and_variational_framework_teaching_example",
        "pde_modeling_and_weak_boundary_confirmation",
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "comsol_multiphysics_workflow_reference"
    },
    {
        "mesh_element_research_reproduction",
        "mesh_and_element_management_research_reproduction",
        "discretization_strategy_and_solver_configuration",
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fenicsx_result_interpretation_threshold"
    },
    {
        "hardware_promotion_evaluation",
        "avx2_avx512_cuda_hardware_promotion_evaluation",
        "discretization_strategy_and_solver_configuration",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "ansys_mechanical_capability_threshold"
    },
    {
        "external_bridge_exit_plan",
        "temporary_bridge_replacement_and_exit_checklist",
        "geometry_mesh_and_material_asset_loading",
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "comsol_multiphysics_workflow_reference"
    }
};

static const hala_fem_stage_deliverable_t g_hala_fem_stage_deliverables[] = {
    {
        "foundation_function_contracts",
        "function",
        "pde_fem_result_object_pack",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_performance_baseline",
        "performance",
        HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer"
    },
    {
        "foundation_diagnostic_contracts",
        "diagnostics",
        HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_reference_documentation",
        "documentation",
        HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_task_sheet_bundle",
        "workflow_tasks",
        "rsrc/hala-fem/assets/variational_task_sheet.jsonl",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_template_assets",
        "templates",
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_public_samples",
        "public_samples",
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_acceptance_bundle",
        "acceptance",
        "multiphysics_regression_sample_pack/acceptance_report",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    },
    {
        "foundation_bridge_exit_checklist",
        "bridge_exit",
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "finite_element_algorithm_engineer"
    },
    {
        "foundation_workspace_entry",
        "workspace_entry",
        "desktop_shell.workspace/variational_workspace_entry",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "finite_element_algorithm_engineer,finite_element_application_researcher"
    }
};

static const hala_fem_external_bridge_t g_hala_fem_external_bridges[] = {
    {
        "comsol_workflow_reference_bridge",
        "COMSOL Multiphysics",
        "workflow organization, migration wording, and teaching sample acceptance reference only",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "promote HaLa-owned weak form objects, constraint records, and workspace assets before first_usable_capability",
        "all public workflows complete through self-developed formal objects without COMSOL-side assets"
    },
    {
        "ansys_mechanical_capability_threshold_bridge",
        "Ansys Mechanical",
        "capability thresholds, result explanation wording, and hardware-promotion comparison only",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "retain thresholds but require HaLa-owned regression packs and solver cache packs during cross_module_coordination",
        "performance and stability gates are evaluated only from HaLa-owned cache and regression packs"
    },
    {
        "fenicsx_result_interpretation_bridge",
        "FEniCSx",
        "template assets and result interpretation standards only",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "replace FEniCSx-oriented template wording with self-hosted weak-form teaching and reproduction packs",
        "public templates and interpretation reports no longer require FEniCSx references"
    },
    {
        "fenics_runtime_validation_bridge",
        "FEniCS_dolfin",
        "internal validation of weak form assembly and baseline solution checks only",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        "retire the runtime bridge once self-developed weak-form entry and regression packs serve every public workflow",
        "all public workflows run through HaLa FEM foundation objects without FEniCS runtime dispatch"
    }
};

static const hala_fem_capability_promotion_rule_t g_hala_fem_capability_promotion_rules[] = {
    {
        "comsol_workflow_migration_reference",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FIRST_USABLE,
        HALA_FEM_PROMOTION_RETIRE_AND_REPLACE,
        "public task sheets, teaching templates, and regression samples are loaded from HaLa-owned weak_form_object, variational_formulation_archive, constraint_record, and interpretation_report assets without COMSOL-side artifacts",
        HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ",multiphysics_regression_sample_pack/variational_sample_pack/teaching_example,desktop_shell.workspace/variational_workspace_entry"
    },
    {
        "ansys_mechanical_capability_threshold",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_CROSS_MODULE,
        HALA_FEM_PROMOTION_KEEP_INTERNAL_VALIDATION,
        "comparison thresholds remain reference-only while functional, numerical, and performance acceptance decisions are derived exclusively from HaLa-owned cache packs and regression sample packs",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report"
    },
    {
        "fenicsx_result_interpretation_threshold",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_CROSS_MODULE,
        HALA_FEM_PROMOTION_RETIRE_AND_REPLACE,
        "teaching and research interpretation_report assets explain result correctness, stability, and workflow reuse without FEniCSx-side wording or runtime lookups",
        "pde_fem_result_object_pack/interpretation_report,multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"
    },
    {
        "avx2_element_integration_batch_evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_PERFORMANCE_CLOSURE,
        HALA_FEM_PROMOTION_PUBLIC_MAINLINE,
        "the AVX2 lane demonstrates user-visible throughput gains on public regression samples without regressing solver_residual_ratio, reference_error_ratio, or diagnostic reuse",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report"
    },
    {
        "avx512_assembly_and_sparse_solver_evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_PERFORMANCE_CLOSURE,
        HALA_FEM_PROMOTION_PUBLIC_MAINLINE,
        "the AVX-512 lane improves end-to-end assembly and sparse solve latency on public workflows while preserving shared runtime diagnostics and peak_storage_bytes_per_dof gates",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report"
    },
    {
        "cuda_element_integration_and_postprocess_evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_PERFORMANCE_CLOSURE,
        HALA_FEM_PROMOTION_PUBLIC_MAINLINE,
        "the CUDA lane improves public element-integration or postprocess workloads enough to change user-facing turnaround time and its outputs remain numerically aligned with the Python reference lane",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",pde_fem_result_object_pack/result_object_pack,multiphysics_regression_sample_pack/acceptance_report"
    },
    {
        "external_bridge_exit_plan",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FIRST_USABLE,
        HALA_FEM_PROMOTION_RETIRE_AND_REPLACE,
        "every public workflow enters through HaLa-owned result packs, cache packs, task sheets, and workspace entry assets without ad hoc bridge scripts or external runtime dispatch",
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ",desktop_shell.workspace/variational_workspace_entry"
    }
};

static const hala_fem_capability_contract_t g_hala_fem_capability_contracts[] = {
    {
        "formal_weak_form_object",
        "Formal Weak Form Object",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object",
        "pde_fem_result_object_pack/weak_form_object",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline contract freezing weak-form objects as the formal PDE and weak-boundary entry surface"
    },
    {
        "formal_variational_formulation_archive",
        "Formal Variational Formulation Archive",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "variational_formulation_archive",
        "assembly_and_solver_cache_pack/variational_formulation_archive",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline contract freezing the archive handoff between PDE modeling, mesh and material loading, and solver configuration"
    },
    {
        "formal_constraint_record",
        "Formal Constraint Record",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "constraint_record",
        "pde_fem_result_object_pack/constraint_record",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline contract freezing weak and strong boundary records with shared runtime diagnostics"
    },
    {
        "formal_interpretation_report",
        "Formal Interpretation Report",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "discretization_strategy_and_solver_configuration",
        "interpretation_report",
        "pde_fem_result_object_pack/interpretation_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline contract freezing result explanation, gate metrics, and researcher-facing interpretation wording"
    },
    {
        "formal_variational_task_sheet",
        "Formal Variational Task Sheet",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "rsrc/hala-fem/assets/variational_task_sheet.jsonl",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline task-sheet entry points freeze the formal teaching and research workflows for algorithm engineers and application researchers"
    },
    {
        "formal_asset_pack_contracts",
        "Formal Asset Pack Contracts",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "pde_fem_result_object_pack,assembly_and_solver_cache_pack,multiphysics_regression_sample_pack",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline asset-pack contracts freeze result, cache, and regression sample bundle boundaries for reuse across the FEM workflow"
    },
    {
        "foundation_acceptance_report",
        "Foundation Acceptance Report",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "multiphysics_regression_sample_pack/acceptance_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline acceptance reporting freezes quantified functional, numerical, and performance gates for long-term regression"
    },
    {
        "foundation_stage_deliverables",
        "Foundation Stage Deliverables",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET "," HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET "," HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET "," HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ",multiphysics_regression_sample_pack/acceptance_report," HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET ",desktop_shell.workspace/variational_workspace_entry",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline stage deliverables freeze the functional, diagnostic, documentation, bridge-exit, template, sample, and workspace outputs required in the foundation phase"
    },
    {
        "formal_variational_workspace_entry",
        "Formal Variational Workspace Entry",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "desktop_shell.workspace/variational_workspace_entry",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline workspace entry freezes the desktop shell, task scheduler, and project-space handoff for FEM foundation assets"
    },
    {
        "workflow_pde_modeling_and_weak_boundary_confirmation",
        "Workflow: PDE Modeling And Weak Boundary Confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation",
        "weak_form_object,constraint_record,variational_formulation_archive",
        "pde_fem_result_object_pack/weak_form_object,pde_fem_result_object_pack/constraint_record,assembly_and_solver_cache_pack/variational_formulation_archive",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline PDE modeling freezes the weak-form object, boundary confirmation record, and archive outputs as a formal workflow lane"
    },
    {
        "workflow_geometry_mesh_and_material_asset_loading",
        "Workflow: Geometry Mesh And Material Asset Loading",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "geometry_mesh_and_material_asset_loading",
        "weak_form_object,variational_formulation_archive",
        "assembly_and_solver_cache_pack/variational_formulation_archive,multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline geometry, mesh, and material loading freezes the archive path that bridges asset loading into assembly and solve preparation"
    },
    {
        "workflow_discretization_strategy_and_solver_configuration",
        "Workflow: Discretization Strategy And Solver Configuration",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "pde_fem_result_object_pack/interpretation_report,pde_fem_result_object_pack/result_object_pack,assembly_and_solver_cache_pack/assembly_solve_cache_pack,desktop_shell.workspace/variational_workspace_entry",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline discretization and solver configuration freezes result, cache, interpretation, and workspace outputs as a formal workflow lane"
    },
    {
        "public_teaching_example_template",
        "Public Teaching Example Template",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline teaching examples freeze a user-facing weak-form workflow template that application researchers can run without low-level implementation knowledge"
    },
    {
        "public_research_reproduction_template",
        "Public Research Reproduction Template",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline research reproduction freezes a patch-test workflow template for algorithm engineers validating mesh and element behavior"
    },
    {
        "stable_json_asset_import_export",
        "Stable JSON Asset Import Export",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        true,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET "," HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET "," HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET "," HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET "," HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        "desktop_shell.workspace,task_scheduler,project_space",
        "",
        "public mainline JSON contracts freeze manifest, task-sheet, and workspace serialization as the official import-export path instead of temporary scripts"
    },
    {
        "comsol_workflow_migration_reference",
        "COMSOL Workflow Migration Reference",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ",multiphysics_regression_sample_pack/variational_sample_pack/teaching_example,desktop_shell.workspace/variational_workspace_entry",
        "desktop_shell.workspace,task_scheduler,project_space",
        "comsol_workflow_migration_reference",
        "internal validation-only workflow reference used to compare organization and migration wording until HaLa-owned assets fully replace external guidance"
    },
    {
        "ansys_mechanical_capability_threshold",
        "Ansys Mechanical Capability Threshold",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "discretization_strategy_and_solver_configuration",
        "interpretation_report",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "ansys_mechanical_capability_threshold",
        "internal validation-only threshold used to benchmark capability expectations without becoming the default implementation or acceptance authority"
    },
    {
        "fenicsx_result_interpretation_threshold",
        "FEniCSx Result Interpretation Threshold",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "discretization_strategy_and_solver_configuration",
        "interpretation_report",
        "pde_fem_result_object_pack/interpretation_report,multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        "desktop_shell.workspace,task_scheduler,project_space",
        "fenicsx_result_interpretation_threshold",
        "internal validation-only reference used to calibrate interpretation wording and template expectations until HaLa-owned explanations stand on their own"
    },
    {
        "avx2_element_integration_batch_evaluation",
        "AVX2 Element Integration Batch Evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "discretization_strategy_and_solver_configuration",
        "variational_formulation_archive,interpretation_report",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "avx2_element_integration_batch_evaluation",
        "internal validation-only hardware lane used to decide whether AVX2 batching delivers enough user-visible value to become a mainline promise"
    },
    {
        "avx512_assembly_and_sparse_solver_evaluation",
        "AVX-512 Assembly And Sparse Solver Evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "discretization_strategy_and_solver_configuration",
        "variational_formulation_archive,interpretation_report",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",assembly_and_solver_cache_pack/assembly_solve_cache_pack,multiphysics_regression_sample_pack/acceptance_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "avx512_assembly_and_sparse_solver_evaluation",
        "internal validation-only hardware lane used to decide whether AVX-512 assembly and sparse solve paths justify a mainline commitment"
    },
    {
        "cuda_element_integration_and_postprocess_evaluation",
        "CUDA Element Integration And Postprocess Evaluation",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "discretization_strategy_and_solver_configuration",
        "variational_formulation_archive,interpretation_report",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ",pde_fem_result_object_pack/result_object_pack,multiphysics_regression_sample_pack/acceptance_report",
        "desktop_shell.workspace,task_scheduler,project_space",
        "cuda_element_integration_and_postprocess_evaluation",
        "internal validation-only GPU lane used to decide whether CUDA integration and postprocess acceleration materially changes turnaround time for public workflows"
    },
    {
        "external_bridge_exit_plan",
        "External Bridge Exit Plan",
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        false,
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ",desktop_shell.workspace/variational_workspace_entry",
        "desktop_shell.workspace,task_scheduler,project_space",
        "external_bridge_exit_plan",
        "internal validation-only bridge checklist used to retire temporary external runtime or format bridges before first usable promotion"
    }
};

static const hala_fem_task_sheet_entry_t g_hala_fem_task_sheet[] = {
    {
        "task.fem.weak_form.teaching.001",
        "Weak Form Teaching Example",
        "weak_form_and_variational_framework_teaching_example",
        "finite_element_application_researcher",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report,result_object_pack,assembly_solve_cache_pack,workspace_entry",
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example,pde_fem_result_object_pack/result_object_pack/teaching_example,assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example,desktop_shell.workspace/variational_workspace_entry",
        "acceptance_case.fem_variational_teaching_example",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "comsol_multiphysics_workflow_reference",
        "rsrc/hala-fem/assets/variational_task_sheet.jsonl"
    },
    {
        "task.fem.mesh_research.001",
        "Mesh And Element Research Reproduction",
        "mesh_and_element_management_research_reproduction",
        "finite_element_algorithm_engineer",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report,result_object_pack,assembly_solve_cache_pack,workspace_entry",
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction,pde_fem_result_object_pack/result_object_pack/research_reproduction,assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction,desktop_shell.workspace/variational_workspace_entry",
        "acceptance_case.fem_variational_research_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fenicsx_result_interpretation_threshold",
        "rsrc/hala-fem/assets/variational_task_sheet.jsonl"
    }
};

static const hala_fem_weak_form_term_t g_hala_fem_teaching_terms[] = {
    {
        "diffusion_bilinear",
        "grad_dot_grad",
        HALA_FEM_WEAK_SIDE_LHS,
        "conductivity",
        "u,v",
        "domain",
        HALA_FEM_WEAK_LINEAR,
        "shared_runtime_error_model,weak_boundary_confirmation"
    },
    {
        "source_linear",
        "field_load",
        HALA_FEM_WEAK_SIDE_RHS,
        "source",
        "v",
        "domain",
        HALA_FEM_WEAK_LINEAR,
        "shared_runtime_error_model"
    }
};

static const hala_fem_weak_form_term_t g_hala_fem_research_terms[] = {
    {
        "elasticity_bilinear",
        "strain_stress_inner",
        HALA_FEM_WEAK_SIDE_LHS,
        "D",
        "u,v",
        "domain",
        HALA_FEM_WEAK_LINEAR,
        "shared_runtime_error_model,weak_boundary_confirmation"
    },
    {
        "body_force_linear",
        "vector_load",
        HALA_FEM_WEAK_SIDE_RHS,
        "body_force",
        "v",
        "domain",
        HALA_FEM_WEAK_LINEAR,
        "shared_runtime_error_model"
    }
};

static const hala_fem_weak_form_object_t g_hala_fem_teaching_weak_form = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "weak_form_object.scalar_diffusion_teaching",
    "Scalar Diffusion Teaching Weak Form",
    "scalar_diffusion",
    2,
    "u",
    "v",
    "conductivity,source",
    g_hala_fem_teaching_terms,
    HALA_FEM_ARRAY_COUNT(g_hala_fem_teaching_terms),
    "dirichlet,default_natural",
    "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
    "shared_runtime_error_model,diagnostic_tag_reuse,tensor_sparse_container_reuse",
    HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
    "pde_fem_result_object_pack/weak_form_object"
};

static const hala_fem_weak_form_object_t g_hala_fem_research_weak_form = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "weak_form_object.linear_elasticity_patch_test",
    "Linear Elasticity Patch Test Weak Form",
    "linear_elasticity_plane_stress",
    2,
    "u",
    "v",
    "D,body_force",
    g_hala_fem_research_terms,
    HALA_FEM_ARRAY_COUNT(g_hala_fem_research_terms),
    "dirichlet,neumann,default_natural",
    "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
    "shared_runtime_error_model,diagnostic_tag_reuse,tensor_sparse_container_reuse",
    HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
    "pde_fem_result_object_pack/weak_form_object"
};

static const hala_fem_variational_formulation_archive_t g_hala_fem_teaching_archive = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "variational_formulation_archive.scalar_diffusion_teaching",
    "weak_form_object.scalar_diffusion_teaching",
    "continuous_galerkin_scalar_diffusion",
    "pde.scalar_diffusion.unit_square_linear_profile",
    "mesh.unit_square.tri3.4x4",
    "material.isotropic.conductivity.unit",
    "discretization.tri3.galerkin.scalar",
    "solver.numpy.direct_dense",
    "python_dense_reference",
    "python_dense_reference,avx2_element_integration_batch,avx512_assembly_sparse_batch,cuda_element_integration_postprocess",
    "comsol_multiphysics_workflow_reference,ansys_mechanical_capability_threshold,fenicsx_result_interpretation_threshold",
    "desktop_shell.workspace,task_scheduler,project_space",
    "assembly_and_solver_cache_pack/variational_formulation_archive"
};

static const hala_fem_variational_formulation_archive_t g_hala_fem_research_archive = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "variational_formulation_archive.linear_elasticity_patch_test",
    "weak_form_object.linear_elasticity_patch_test",
    "continuous_galerkin_linear_elasticity",
    "pde.linear_elasticity.affine_patch_test",
    "mesh.rectangle.2x1.tri3.4x2",
    "material.isotropic.plane_stress.steel_like",
    "discretization.tri3.galerkin.vector",
    "solver.numpy.direct_dense",
    "python_dense_reference",
    "python_dense_reference,avx2_element_integration_batch,avx512_assembly_sparse_batch,cuda_element_integration_postprocess",
    "comsol_multiphysics_workflow_reference,ansys_mechanical_capability_threshold,fenicsx_result_interpretation_threshold",
    "desktop_shell.workspace,task_scheduler,project_space",
    "assembly_and_solver_cache_pack/variational_formulation_archive"
};

static const hala_fem_constraint_record_t g_hala_fem_teaching_constraints[] = {
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "constraint_record.scalar_diffusion.left_dirichlet",
        "weak_form_object.scalar_diffusion_teaching",
        HALA_FEM_CONSTRAINT_DIRICHLET,
        "x=0",
        "u",
        0,
        "strong_elimination",
        "u=0",
        "0.0",
        "pde_modeling_and_weak_boundary_confirmation",
        "shared_runtime_error_model,boundary_confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_fem_result_object_pack/constraint_record"
    },
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "constraint_record.scalar_diffusion.right_dirichlet",
        "weak_form_object.scalar_diffusion_teaching",
        HALA_FEM_CONSTRAINT_DIRICHLET,
        "x=1",
        "u",
        0,
        "strong_elimination",
        "u=1",
        "1.0",
        "pde_modeling_and_weak_boundary_confirmation",
        "shared_runtime_error_model,boundary_confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_fem_result_object_pack/constraint_record"
    },
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "constraint_record.scalar_diffusion.default_natural",
        "weak_form_object.scalar_diffusion_teaching",
        HALA_FEM_CONSTRAINT_DEFAULT_NATURAL,
        "y=0_and_y=1",
        "u",
        0,
        "weak_flux_default",
        "q_n=0",
        "0.0",
        "pde_modeling_and_weak_boundary_confirmation",
        "shared_runtime_error_model,weak_boundary_confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_fem_result_object_pack/constraint_record"
    }
};

static const hala_fem_constraint_record_t g_hala_fem_research_constraints[] = {
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "constraint_record.linear_elasticity.boundary_u",
        "weak_form_object.linear_elasticity_patch_test",
        HALA_FEM_CONSTRAINT_DIRICHLET,
        "all_boundary_nodes",
        "u",
        0,
        "strong_elimination",
        "u_x=0.0001*x",
        "0.0001",
        "discretization_strategy_and_solver_configuration",
        "shared_runtime_error_model,boundary_confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_fem_result_object_pack/constraint_record"
    },
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "constraint_record.linear_elasticity.boundary_v",
        "weak_form_object.linear_elasticity_patch_test",
        HALA_FEM_CONSTRAINT_DIRICHLET,
        "all_boundary_nodes",
        "u",
        1,
        "strong_elimination",
        "u_y=-0.00002*y",
        "-0.00002",
        "discretization_strategy_and_solver_configuration",
        "shared_runtime_error_model,boundary_confirmation",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "pde_fem_result_object_pack/constraint_record"
    }
};

static const hala_fem_interpretation_report_t g_hala_fem_teaching_report = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "interpretation_report.scalar_diffusion_teaching",
    "weak_form_object.scalar_diffusion_teaching",
    "variational_formulation_archive.scalar_diffusion_teaching",
    "fem_variational_teaching_example",
    "teaching_example,scalar_diffusion,weak_form_frozen_object",
    1.0,
    1.0,
    3.199209588347123e-16,
    2.214887977831648e-16,
    15.292525833950934,
    292.8,
    1.0,
    1.0,
    1.0,
    true,
    "pde_fem_result_object_pack/interpretation_report"
};

static const hala_fem_interpretation_report_t g_hala_fem_research_report = {
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    "interpretation_report.linear_elasticity_patch_test",
    "weak_form_object.linear_elasticity_patch_test",
    "variational_formulation_archive.linear_elasticity_patch_test",
    "fem_variational_research_patch_test",
    "research_reproduction,mesh_and_element_management,linear_elasticity_patch_test",
    1.0,
    1.0,
    2.4439361696917575e-16,
    3.5160305227134565e-17,
    3.8909927946789438,
    267.2,
    1.0,
    1.0,
    1.0,
    true,
    "pde_fem_result_object_pack/interpretation_report"
};

static const hala_fem_weak_form_object_t* const g_hala_fem_weak_form_objects[] = {
    &g_hala_fem_teaching_weak_form,
    &g_hala_fem_research_weak_form
};

static const hala_fem_variational_formulation_archive_t* const g_hala_fem_variational_archives[] = {
    &g_hala_fem_teaching_archive,
    &g_hala_fem_research_archive
};

static const hala_fem_interpretation_report_t* const g_hala_fem_interpretation_reports[] = {
    &g_hala_fem_teaching_report,
    &g_hala_fem_research_report
};

static const hala_fem_result_object_pack_t g_hala_fem_result_object_packs[] = {
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "result_object_pack.scalar_diffusion_teaching",
        "fem_variational_teaching_example",
        "temperature",
        "25",
        "0.0|0.24999999999999992|0.49999999999999983|0.7499999999999998",
        &g_hala_fem_teaching_weak_form,
        &g_hala_fem_teaching_archive,
        g_hala_fem_teaching_constraints,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_teaching_constraints),
        &g_hala_fem_teaching_report,
        "desktop_shell.workspace,task_scheduler,project_space",
        "pde_fem_result_object_pack/result_object_pack/teaching_example"
    },
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "result_object_pack.linear_elasticity_patch_test",
        "fem_variational_research_patch_test",
        "displacement",
        "15x2",
        "0.0,-0.0|5e-05,-0.0|0.0001,-0.0|0.00015000000000000001,-0.0",
        &g_hala_fem_research_weak_form,
        &g_hala_fem_research_archive,
        g_hala_fem_research_constraints,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_research_constraints),
        &g_hala_fem_research_report,
        "desktop_shell.workspace,task_scheduler,project_space",
        "pde_fem_result_object_pack/result_object_pack/research_reproduction"
    }
};

static const hala_fem_assembly_solve_cache_pack_t g_hala_fem_assembly_solve_cache_packs[] = {
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "assembly_solve_cache_pack.scalar_diffusion_teaching",
        "fem_variational_teaching_example",
        "python_dense_reference",
        "python_dense_reference",
        "numpy.linalg.solve",
        "25x25",
        "25",
        25u,
        15u,
        105u,
        7320u,
        3.199209588347123e-16,
        2.214887977831648e-16,
        15.292525833950934,
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example"
    },
    {
        HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
        HALA_FEM_VARIATIONAL_VERSION_TAG,
        "assembly_solve_cache_pack.linear_elasticity_patch_test",
        "fem_variational_research_patch_test",
        "python_dense_reference",
        "python_dense_reference",
        "numpy.linalg.solve",
        "30x30",
        "30",
        30u,
        6u,
        264u,
        8016u,
        2.4439361696917575e-16,
        3.5160305227134565e-17,
        3.8909927946789438,
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction"
    }
};

static const hala_fem_regression_sample_t g_hala_fem_regression_samples[] = {
    {
        "fem_variational_teaching_example",
        "weak_form_and_variational_framework_teaching_example",
        "pde_modeling_and_weak_boundary_confirmation",
        "comsol_multiphysics_workflow_reference",
        true,
        "temperature",
        "25",
        &g_hala_fem_teaching_weak_form,
        &g_hala_fem_teaching_archive,
        g_hala_fem_teaching_constraints,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_teaching_constraints),
        &g_hala_fem_teaching_report,
        "pde_fem_result_object_pack/result_object_pack/teaching_example",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
        "variational_sample_pack.teaching_example",
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example"
    },
    {
        "fem_variational_research_patch_test",
        "mesh_and_element_management_research_reproduction",
        "discretization_strategy_and_solver_configuration",
        "fenicsx_result_interpretation_threshold",
        true,
        "displacement",
        "15x2",
        &g_hala_fem_research_weak_form,
        &g_hala_fem_research_archive,
        g_hala_fem_research_constraints,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_research_constraints),
        &g_hala_fem_research_report,
        "pde_fem_result_object_pack/result_object_pack/research_reproduction",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
        "variational_sample_pack.research_reproduction",
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"
    }
};

static const hala_fem_acceptance_case_t g_hala_fem_acceptance_cases[] = {
    {
        "acceptance_case.fem_variational_teaching_example",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        "scalar diffusion teaching example",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "fem_variational_teaching_example",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        1.0,
        1.0,
        1.0e-9,
        1.0e-10,
        1.0e10,
        32768.0,
        true,
        "comsol_multiphysics_workflow_reference",
        "pde_fem_result_object_pack/result_object_pack/teaching_example",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example"
    },
    {
        "acceptance_case.fem_variational_research_patch_test",
        HALA_FEM_STAGE_FOUNDATION_FREEZE,
        "linear elasticity patch-test research reproduction",
        "pde_modeling_and_weak_boundary_confirmation,geometry_mesh_and_material_asset_loading,discretization_strategy_and_solver_configuration",
        "fem_variational_research_patch_test",
        "weak_form_object,variational_formulation_archive,constraint_record,interpretation_report",
        1.0,
        1.0,
        1.0e-9,
        1.0e-10,
        1.0e10,
        32768.0,
        true,
        "fenicsx_result_interpretation_threshold",
        "pde_fem_result_object_pack/result_object_pack/research_reproduction",
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction"
    }
};

static const hala_fem_acceptance_report_t g_hala_fem_acceptance_report = {
    "acceptance_report.weak_form_variational_framework",
    1.0,
    1.0,
    1.0,
    1.0,
    3.199209588347123e-16,
    2.214887977831648e-16,
    15.292525833950934,
    292.8,
    true,
    "multiphysics_regression_sample_pack/acceptance_report"
};

static const hala_fem_gate_evaluation_t g_hala_fem_acceptance_gate_evaluations[] = {
    {
        "formal_object_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "formal_object_coverage_ratio",
        ">=",
        1.0,
        1.0,
        true
    },
    {
        "workflow_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "workflow_coverage_ratio",
        ">=",
        1.0,
        1.0,
        true
    },
    {
        "public_task_sheet_coverage",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "public_task_sheet_ratio",
        ">=",
        1.0,
        1.0,
        true
    },
    {
        "public_acceptance_case_pass",
        HALA_FEM_GATE_FUNCTIONAL_COMPLETENESS,
        "public_acceptance_case_pass_ratio",
        ">=",
        1.0,
        1.0,
        true
    },
    {
        "solver_residual",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "solver_residual_ratio",
        "<=",
        1.0e-9,
        3.199209588347123e-16,
        true
    },
    {
        "reference_error",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "reference_error_ratio",
        "<=",
        1.0e-10,
        2.214887977831648e-16,
        true
    },
    {
        "condition_estimate",
        HALA_FEM_GATE_NUMERICAL_STABILITY,
        "condition_estimate",
        "<=",
        1.0e10,
        15.292525833950934,
        true
    },
    {
        "peak_storage_bytes_per_dof",
        HALA_FEM_GATE_PERFORMANCE_CEILING,
        "peak_storage_bytes_per_dof",
        "<=",
        32768.0,
        292.8,
        true
    }
};

static const hala_fem_acceptance_evaluation_t g_hala_fem_acceptance_evaluations[] = {
    {
        &g_hala_fem_acceptance_cases[0],
        &g_hala_fem_regression_samples[0],
        &g_hala_fem_result_object_packs[0],
        &g_hala_fem_assembly_solve_cache_packs[0],
        "",
        1.0,
        1.0,
        3.199209588347123e-16,
        2.214887977831648e-16,
        15.292525833950934,
        292.8,
        true
    },
    {
        &g_hala_fem_acceptance_cases[1],
        &g_hala_fem_regression_samples[1],
        &g_hala_fem_result_object_packs[1],
        &g_hala_fem_assembly_solve_cache_packs[1],
        "",
        1.0,
        1.0,
        2.4439361696917575e-16,
        3.5160305227134565e-17,
        3.8909927946789438,
        267.2,
        true
    }
};

static const hala_fem_workspace_entry_t g_hala_fem_workspace_entry = {
    "workspace_entry.weak_form_variational_framework",
    HALA_FEM_FOUNDATION_PACKET_ID,
    "fem_variational_teaching_example,fem_variational_research_patch_test",
    "acceptance_report.weak_form_variational_framework",
    "desktop_shell.workspace,task_scheduler,project_space",
    HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples),
    "desktop_shell.workspace/variational_workspace_entry"
};

static const hala_fem_public_workflow_entry_t g_hala_fem_public_workflow_entries[] = {
    {
        "public_workflow_entry.task.fem.weak_form.teaching.001",
        HALA_FEM_STAGE_FIRST_USABLE,
        &g_hala_fem_task_sheet[0],
        &g_hala_fem_acceptance_cases[0],
        &g_hala_fem_acceptance_evaluations[0],
        &g_hala_fem_regression_samples[0],
        &g_hala_fem_result_object_packs[0],
        &g_hala_fem_assembly_solve_cache_packs[0],
        &g_hala_fem_workspace_entry,
        "python_dense_reference",
        true,
        true
    },
    {
        "public_workflow_entry.task.fem.mesh_research.001",
        HALA_FEM_STAGE_FIRST_USABLE,
        &g_hala_fem_task_sheet[1],
        &g_hala_fem_acceptance_cases[1],
        &g_hala_fem_acceptance_evaluations[1],
        &g_hala_fem_regression_samples[1],
        &g_hala_fem_result_object_packs[1],
        &g_hala_fem_assembly_solve_cache_packs[1],
        &g_hala_fem_workspace_entry,
        "python_dense_reference",
        true,
        true
    }
};

static const hala_fem_formal_asset_descriptor_t g_hala_fem_formal_asset_descriptors[] = {
    {
        "foundation_manifest",
        "foundation_manifest",
        "json",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "task_sheet",
        "task_sheet",
        "jsonl",
        HALA_FEM_TASK_SHEET_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "workspace_entry",
        "workspace_entry",
        "json",
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        "workspace_entry.weak_form_variational_framework",
        false,
        false
    },
    {
        "diagnostic_contract",
        "diagnostic_contract",
        "json",
        HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "performance_baseline",
        "performance_baseline",
        "json",
        HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "public_workflow_guide",
        "public_workflow_guide",
        "json",
        HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "reference_workflow_guide",
        "reference_workflow_guide",
        "json",
        HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "hardware_promotion_plan",
        "hardware_promotion_plan",
        "json",
        HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "external_bridge_exit_plan",
        "external_bridge_exit_plan",
        "json",
        HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "first_usable_readiness_report",
        "first_usable_readiness_report",
        "json",
        HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        "fem_first_usable_readiness_report",
        NULL,
        false,
        false
    },
    {
        "foundation_packet",
        "foundation_packet",
        "manifest_subobject",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "capability_contracts",
        "capability_contract_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "formal_weak_form_object,formal_variational_formulation_archive,formal_constraint_record,"
        "formal_interpretation_report,formal_variational_task_sheet,formal_asset_pack_contracts,"
        "foundation_acceptance_report,foundation_stage_deliverables,formal_variational_workspace_entry,"
        "workflow_pde_modeling_and_weak_boundary_confirmation,"
        "workflow_geometry_mesh_and_material_asset_loading,"
        "workflow_discretization_strategy_and_solver_configuration,"
        "public_teaching_example_template,public_research_reproduction_template,"
        "stable_json_asset_import_export,comsol_workflow_migration_reference,"
        "ansys_mechanical_capability_threshold,fenicsx_result_interpretation_threshold,"
        "avx2_element_integration_batch_evaluation,avx512_assembly_and_sparse_solver_evaluation,"
        "cuda_element_integration_and_postprocess_evaluation,external_bridge_exit_plan",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "pde_fem_result_object_pack",
        "formal_asset_pack_bundle",
        "manifest_bundle",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "pde_fem_result_object_pack/weak_form_object,pde_fem_result_object_pack/constraint_record,"
        "pde_fem_result_object_pack/interpretation_report,pde_fem_result_object_pack/result_object_pack",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "assembly_and_solver_cache_pack",
        "formal_asset_pack_bundle",
        "manifest_bundle",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "assembly_and_solver_cache_pack/variational_formulation_archive,"
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "multiphysics_regression_sample_pack",
        "formal_asset_pack_bundle",
        "manifest_bundle",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "multiphysics_regression_sample_pack/variational_sample_pack,"
        "multiphysics_regression_sample_pack/acceptance_report",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "pde_fem_result_object_pack/weak_form_object",
        "weak_form_object_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "weak_form_object.scalar_diffusion_teaching,weak_form_object.linear_elasticity_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "assembly_and_solver_cache_pack/variational_formulation_archive",
        "variational_formulation_archive_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "variational_formulation_archive.scalar_diffusion_teaching,"
        "variational_formulation_archive.linear_elasticity_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "pde_fem_result_object_pack/constraint_record",
        "constraint_record_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "constraint_record.scalar_diffusion.left_dirichlet,"
        "constraint_record.scalar_diffusion.right_dirichlet,"
        "constraint_record.scalar_diffusion.default_natural,"
        "constraint_record.linear_elasticity.boundary_u,"
        "constraint_record.linear_elasticity.boundary_v",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "pde_fem_result_object_pack/interpretation_report",
        "interpretation_report_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "interpretation_report.scalar_diffusion_teaching,"
        "interpretation_report.linear_elasticity_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "pde_fem_result_object_pack/result_object_pack",
        "result_object_pack_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "fem_variational_teaching_example,fem_variational_research_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
        "assembly_solve_cache_pack_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "fem_variational_teaching_example,fem_variational_research_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "multiphysics_regression_sample_pack/variational_sample_pack",
        "regression_sample_pack_collection",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        "fem_variational_teaching_example,fem_variational_research_patch_test",
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        NULL,
        false,
        false
    },
    {
        "multiphysics_regression_sample_pack/acceptance_report",
        "acceptance_report",
        "manifest_subobject",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        "acceptance_report.weak_form_variational_framework",
        NULL,
        false,
        false
    },
    {
        HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        "workspace_entry",
        "json",
        HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        NULL,
        NULL,
        "workspace_entry.weak_form_variational_framework",
        false,
        false
    },
    {
        "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        "regression_sample_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_teaching_example",
        NULL,
        NULL,
        true,
        true
    },
    {
        "pde_fem_result_object_pack/result_object_pack/teaching_example",
        "result_object_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_teaching_example",
        NULL,
        NULL,
        true,
        true
    },
    {
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
        "assembly_solve_cache_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_teaching_example",
        NULL,
        NULL,
        true,
        true
    },
    {
        "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        "regression_sample_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_research_patch_test",
        NULL,
        NULL,
        true,
        true
    },
    {
        "pde_fem_result_object_pack/result_object_pack/research_reproduction",
        "result_object_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_research_patch_test",
        NULL,
        NULL,
        true,
        true
    },
    {
        "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
        "assembly_solve_cache_pack",
        "manifest_section",
        HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        NULL,
        NULL,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE,
        "fem_variational_research_patch_test",
        NULL,
        NULL,
        true,
        true
    }
};

static const hala_fem_formal_asset_descriptor_t* const g_hala_fem_formal_file_assets[] = {
    &g_hala_fem_formal_asset_descriptors[0],
    &g_hala_fem_formal_asset_descriptors[1],
    &g_hala_fem_formal_asset_descriptors[2],
    &g_hala_fem_formal_asset_descriptors[3],
    &g_hala_fem_formal_asset_descriptors[4],
    &g_hala_fem_formal_asset_descriptors[5],
    &g_hala_fem_formal_asset_descriptors[6],
    &g_hala_fem_formal_asset_descriptors[7],
    &g_hala_fem_formal_asset_descriptors[8],
    &g_hala_fem_formal_asset_descriptors[9]
};

static const char* const* hala_fem__formal_asset_pack_members_for(
    const char* pack_id,
    size_t* out_count)
{
    if (out_count != NULL) {
        *out_count = 0u;
    }
    if (pack_id == NULL) {
        return NULL;
    }
    if (strcmp(pack_id, "pde_fem_result_object_pack") == 0) {
        if (out_count != NULL) {
            *out_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_pde_fem_result_object_pack_members);
        }
        return g_hala_fem_pde_fem_result_object_pack_members;
    }
    if (strcmp(pack_id, "assembly_and_solver_cache_pack") == 0) {
        if (out_count != NULL) {
            *out_count =
                HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_and_solver_cache_pack_members);
        }
        return g_hala_fem_assembly_and_solver_cache_pack_members;
    }
    if (strcmp(pack_id, "multiphysics_regression_sample_pack") == 0) {
        if (out_count != NULL) {
            *out_count =
                HALA_FEM_ARRAY_COUNT(g_hala_fem_multiphysics_regression_sample_pack_members);
        }
        return g_hala_fem_multiphysics_regression_sample_pack_members;
    }
    return NULL;
}

static const char* hala_fem__formal_file_asset_payload_from_descriptor(
    const hala_fem_formal_asset_descriptor_t* descriptor)
{
    if (descriptor == NULL || descriptor->asset_id == NULL) {
        return NULL;
    }
    if (strcmp(descriptor->asset_id, "foundation_manifest") == 0) {
        return g_hala_fem_variational_foundation_freeze_json;
    }
    if (strcmp(descriptor->asset_id, "task_sheet") == 0) {
        return g_hala_fem_variational_task_sheet_jsonl;
    }
    if (strcmp(descriptor->asset_id, "workspace_entry") == 0) {
        return g_hala_fem_variational_workspace_entry_json;
    }
    if (strcmp(descriptor->asset_id, "diagnostic_contract") == 0) {
        return g_hala_fem_variational_diagnostic_contract_json;
    }
    if (strcmp(descriptor->asset_id, "performance_baseline") == 0) {
        return g_hala_fem_variational_performance_baseline_json;
    }
    if (strcmp(descriptor->asset_id, "public_workflow_guide") == 0) {
        return g_hala_fem_variational_public_workflow_guide_json;
    }
    if (strcmp(descriptor->asset_id, "reference_workflow_guide") == 0) {
        return g_hala_fem_variational_reference_workflow_guide_json;
    }
    if (strcmp(descriptor->asset_id, "hardware_promotion_plan") == 0) {
        return g_hala_fem_variational_hardware_promotion_plan_json;
    }
    if (strcmp(descriptor->asset_id, "external_bridge_exit_plan") == 0) {
        return g_hala_fem_variational_external_bridge_exit_plan_json;
    }
    if (strcmp(descriptor->asset_id, "first_usable_readiness_report") == 0) {
        return g_hala_fem_variational_first_usable_readiness_json;
    }
    return NULL;
}

static const char* hala_fem__skip_utf8_bom(const char* text)
{
    const unsigned char* bytes = (const unsigned char*)text;
    if (text == NULL) {
        return NULL;
    }
    if (strlen(text) >= 3u
        && bytes[0] == 0xEFu
        && bytes[1] == 0xBBu
        && bytes[2] == 0xBFu) {
        return text + 3;
    }
    return text;
}

static int hala_fem__next_canonical_json_char(
    const char** cursor,
    bool* in_string,
    bool* escaped)
{
    const unsigned char* current;
    if (cursor == NULL || *cursor == NULL || in_string == NULL || escaped == NULL) {
        return -1;
    }
    current = (const unsigned char*)(*cursor);
    while (*current != '\0') {
        const unsigned char ch = *current++;
        if (!*in_string) {
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f' || ch == '\v') {
                continue;
            }
            if (ch == '"') {
                *in_string = true;
                *escaped = false;
            }
            *cursor = (const char*)current;
            return (int)ch;
        }
        if (*escaped) {
            *escaped = false;
            *cursor = (const char*)current;
            return (int)ch;
        }
        if (ch == '\\') {
            *escaped = true;
        } else if (ch == '"') {
            *in_string = false;
        }
        *cursor = (const char*)current;
        return (int)ch;
    }
    *cursor = (const char*)current;
    return -1;
}

static bool hala_fem__json_text_equivalent(const char* expected, const char* observed)
{
    const char* expected_cursor;
    const char* observed_cursor;
    bool expected_in_string = false;
    bool observed_in_string = false;
    bool expected_escaped = false;
    bool observed_escaped = false;

    if (expected == NULL || observed == NULL) {
        return false;
    }
    expected_cursor = hala_fem__skip_utf8_bom(expected);
    observed_cursor = hala_fem__skip_utf8_bom(observed);
    for (;;) {
        const int expected_char = hala_fem__next_canonical_json_char(
            &expected_cursor,
            &expected_in_string,
            &expected_escaped
        );
        const int observed_char = hala_fem__next_canonical_json_char(
            &observed_cursor,
            &observed_in_string,
            &observed_escaped
        );
        if (expected_char != observed_char) {
            return false;
        }
        if (expected_char < 0) {
            return !expected_in_string
                && !observed_in_string
                && !expected_escaped
                && !observed_escaped;
        }
    }
}

static hala_status_t hala_fem__validate_formal_file_asset_payload(
    const hala_fem_formal_asset_descriptor_t* descriptor,
    const char* payload)
{
    const char* expected_payload;
    if (descriptor == NULL || payload == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    expected_payload = hala_fem__formal_file_asset_payload_from_descriptor(descriptor);
    if (expected_payload == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (strcmp(expected_payload, payload) == 0) {
        return HALA_OK;
    }
    return hala_fem__json_text_equivalent(expected_payload, payload)
        ? HALA_OK
        : (hala_status_t)HALA_ERR_FORMAT;
}

static const char* const g_hala_fem_asset_paths[] = {
    HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
    HALA_FEM_TASK_SHEET_FILE_ASSET,
    HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
    HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
    HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
    HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET
};

static const char* const g_hala_fem_formal_asset_catalog[] = {
    "foundation_manifest",
    "task_sheet",
    "workspace_entry",
    "diagnostic_contract",
    "performance_baseline",
    "public_workflow_guide",
    "reference_workflow_guide",
    "hardware_promotion_plan",
    "external_bridge_exit_plan",
    "first_usable_readiness_report",
    "foundation_packet",
    "capability_contracts",
    "pde_fem_result_object_pack",
    "assembly_and_solver_cache_pack",
    "multiphysics_regression_sample_pack",
    "pde_fem_result_object_pack/weak_form_object",
    "assembly_and_solver_cache_pack/variational_formulation_archive",
    "pde_fem_result_object_pack/constraint_record",
    "pde_fem_result_object_pack/interpretation_report",
    "pde_fem_result_object_pack/result_object_pack",
    "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
    "multiphysics_regression_sample_pack/variational_sample_pack",
    "multiphysics_regression_sample_pack/acceptance_report",
    HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
    "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
    "pde_fem_result_object_pack/result_object_pack/teaching_example",
    "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
    "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
    "pde_fem_result_object_pack/result_object_pack/research_reproduction",
    "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
    HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
    HALA_FEM_TASK_SHEET_FILE_ASSET,
    HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
    HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
    HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
    HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
    HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
    "assets/" HALA_FEM_FOUNDATION_MANIFEST_ASSET,
    "assets/" HALA_FEM_TASK_SHEET_ASSET,
    "workspace_entry/" HALA_FEM_WORKSPACE_ENTRY_ASSET,
    "assets/" HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET,
    "assets/" HALA_FEM_PERFORMANCE_BASELINE_ASSET,
    "assets/" HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET,
    "assets/" HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET,
    "assets/" HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET,
    "assets/" HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET,
    "assets/" HALA_FEM_FIRST_USABLE_READINESS_ASSET,
    HALA_FEM_FOUNDATION_MANIFEST_ASSET,
    HALA_FEM_TASK_SHEET_ASSET,
    HALA_FEM_WORKSPACE_ENTRY_ASSET,
    HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET,
    HALA_FEM_PERFORMANCE_BASELINE_ASSET,
    HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET,
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET,
    HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET,
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET,
    HALA_FEM_FIRST_USABLE_READINESS_ASSET
};

static const hala_fem_foundation_packet_t g_hala_fem_foundation_packet = {
    HALA_FEM_FOUNDATION_PACKET_ID,
    HALA_FEM_STAGE_FOUNDATION_FREEZE,
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
    HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_objects),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_packs),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_workflows),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gates),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_cases),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_template_assets),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_external_bridges),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_shared_foundation_reuse_points),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_runtime_alignment),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_integration_targets),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_reference_profiles),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_hardware_lanes),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_result_object_packs),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_solve_cache_packs),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gate_evaluations),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_evaluations)
};

static const hala_fem_foundation_freeze_snapshot_t g_hala_fem_foundation_freeze_snapshot = {
    HALA_FEM_FOUNDATION_PACKET_ID,
    HALA_FEM_STAGE_FOUNDATION_FREEZE,
    HALA_FEM_VARIATIONAL_SCHEMA_VERSION,
    HALA_FEM_VARIATIONAL_VERSION_TAG,
    HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
    true,
    "formal_weak_form_object,formal_variational_formulation_archive,formal_constraint_record,"
    "formal_interpretation_report,formal_variational_task_sheet,formal_asset_pack_contracts,"
    "foundation_acceptance_report,foundation_stage_deliverables,"
    "formal_variational_workspace_entry,"
    "workflow_pde_modeling_and_weak_boundary_confirmation,"
    "workflow_geometry_mesh_and_material_asset_loading,"
    "workflow_discretization_strategy_and_solver_configuration,"
    "public_teaching_example_template,public_research_reproduction_template,"
    "stable_json_asset_import_export",
    "comsol_workflow_migration_reference,ansys_mechanical_capability_threshold,"
    "fenicsx_result_interpretation_threshold,avx2_element_integration_batch_evaluation,"
    "avx512_assembly_and_sparse_solver_evaluation,"
    "cuda_element_integration_and_postprocess_evaluation,external_bridge_exit_plan",
    "formal_weak_form_object,formal_variational_formulation_archive,formal_constraint_record,"
    "formal_interpretation_report,formal_variational_task_sheet,formal_asset_pack_contracts,"
    "foundation_acceptance_report,foundation_stage_deliverables,"
    "formal_variational_workspace_entry,"
    "workflow_pde_modeling_and_weak_boundary_confirmation,"
    "workflow_geometry_mesh_and_material_asset_loading,"
    "workflow_discretization_strategy_and_solver_configuration,"
    "public_teaching_example_template,public_research_reproduction_template,"
    "stable_json_asset_import_export,comsol_workflow_migration_reference,"
    "ansys_mechanical_capability_threshold,fenicsx_result_interpretation_threshold,"
    "avx2_element_integration_batch_evaluation,"
    "avx512_assembly_and_sparse_solver_evaluation,"
    "cuda_element_integration_and_postprocess_evaluation,external_bridge_exit_plan",
    "runtime.error_model,runtime.diagnostic_tags,memory.object_pool,"
    "array.tensor_sparse_container,numeric.special_function_core",
    "desktop_shell.workspace,task_scheduler,project_space",
    "comsol_multiphysics_workflow_reference,ansys_mechanical_capability_threshold,"
    "fenicsx_result_interpretation_threshold",
    "python_dense_reference,avx2_element_integration_batch,"
    "avx512_assembly_sparse_batch,cuda_element_integration_postprocess",
    "shared_runtime_error_model,shared_runtime_diagnostic_tags,shared_memory_object_pool,"
    "shared_tensor_sparse_container,shared_numeric_special_function_core",
    "weak_form_object,variational_formulation_archive,constraint_record,"
    "interpretation_report",
    "pde_modeling_and_weak_boundary_confirmation,"
    "geometry_mesh_and_material_asset_loading,"
    "discretization_strategy_and_solver_configuration",
    "task.fem.weak_form.teaching.001,task.fem.mesh_research.001",
    "acceptance_case.fem_variational_teaching_example,"
    "acceptance_case.fem_variational_research_patch_test",
    "fem_variational_teaching_example,fem_variational_research_patch_test",
    HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET "," HALA_FEM_TASK_SHEET_FILE_ASSET ","
    HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET "," HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET ","
    HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET "," HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET ","
    HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET ","
    HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET ","
    HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET ","
    HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
    HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_runtime_alignment),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_integration_targets),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_reference_profiles),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_hardware_lanes),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_shared_foundation_reuse_points),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_objects),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_workflows),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_cases),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_catalog),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_asset_paths),
    HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gate_evaluations),
    g_hala_fem_acceptance_gate_evaluations
};

static bool hala_fem__is_path_separator(char value)
{
    return value == '/' || value == '\\';
}

static bool hala_fem__path_equals(const char* lhs, const char* rhs)
{
    if (lhs == NULL || rhs == NULL) {
        return lhs == rhs;
    }
    while (*lhs != '\0' && *rhs != '\0') {
        if (hala_fem__is_path_separator(*lhs) && hala_fem__is_path_separator(*rhs)) {
            ++lhs;
            ++rhs;
            continue;
        }
        if (*lhs != *rhs) {
            return false;
        }
        ++lhs;
        ++rhs;
    }
    return *lhs == '\0' && *rhs == '\0';
}

static const char* hala_fem__relative_file_asset_path(const char* file_asset)
{
    static const char prefix[] = "rsrc/hala-fem/";
    const size_t prefix_len = sizeof(prefix) - 1u;
    if (file_asset == NULL) {
        return NULL;
    }
    if (strncmp(file_asset, prefix, prefix_len) == 0) {
        return file_asset + prefix_len;
    }
    return file_asset;
}

static const char* hala_fem__path_basename(const char* path)
{
    const char* basename = path;
    if (path == NULL) {
        return NULL;
    }
    while (*path != '\0') {
        if (hala_fem__is_path_separator(*path)) {
            basename = path + 1;
        }
        ++path;
    }
    return basename;
}

static const char* hala_fem__stage_name(hala_fem_stage_t stage)
{
    switch (stage) {
        case HALA_FEM_STAGE_FOUNDATION_FREEZE:
            return "foundation_freeze";
        case HALA_FEM_STAGE_FIRST_USABLE:
            return "first_usable";
        case HALA_FEM_STAGE_CROSS_MODULE:
            return "cross_module";
        case HALA_FEM_STAGE_PERFORMANCE_CLOSURE:
            return "performance_closure";
        default:
            return NULL;
    }
}

static bool hala_fem__stage_matches_identifier(hala_fem_stage_t stage, const char* identifier)
{
    const char* stage_name = hala_fem__stage_name(stage);
    return stage_name != NULL && identifier != NULL && strcmp(stage_name, identifier) == 0;
}

static hala_status_t hala_fem__duplicate_string(const char* source, char** out_text)
{
    const size_t length = (source != NULL) ? strlen(source) : 0u;
    char* result;
    if (out_text == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_text = NULL;
    if (source == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    result = (char*)hala_alloc(length + 1u);
    if (result == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (length > 0u) {
        memcpy(result, source, length);
    }
    result[length] = '\0';
    *out_text = result;
    return HALA_OK;
}

static bool hala_fem__is_csv_whitespace(char value)
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

static bool hala_fem__csv_contains_token(const char* csv, const char* token, size_t token_len)
{
    const char* cursor;
    if (csv == NULL || token == NULL || token_len == 0u) {
        return false;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        while (*start != '\0' && (*start == ',' || hala_fem__is_csv_whitespace(*start))) {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start && hala_fem__is_csv_whitespace(*(end - 1u))) {
            --end;
        }
        if ((size_t)(end - start) == token_len && strncmp(start, token, token_len) == 0) {
            return true;
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return false;
}

static hala_status_t hala_fem__append_csv_token(char** io_csv, const char* token, size_t token_len)
{
    char* grown;
    size_t current_len;
    if (io_csv == NULL || token == NULL || token_len == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (*io_csv == NULL || (*io_csv)[0] == '\0') {
        grown = (char*)hala_alloc(token_len + 1u);
        if (grown == NULL) {
            return HALA_ERR_ALLOC;
        }
        memcpy(grown, token, token_len);
        grown[token_len] = '\0';
        hala_free(*io_csv);
        *io_csv = grown;
        return HALA_OK;
    }
    current_len = strlen(*io_csv);
    grown = (char*)hala_realloc(*io_csv, current_len + 1u + token_len + 1u);
    if (grown == NULL) {
        return HALA_ERR_ALLOC;
    }
    grown[current_len] = ',';
    memcpy(grown + current_len + 1u, token, token_len);
    grown[current_len + 1u + token_len] = '\0';
    *io_csv = grown;
    return HALA_OK;
}

static hala_status_t hala_fem__merge_csv_tokens(char** io_csv, const char* csv)
{
    const char* cursor;
    hala_status_t status;
    if (io_csv == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (csv == NULL || csv[0] == '\0') {
        return HALA_OK;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        while (*start != '\0' && (*start == ',' || hala_fem__is_csv_whitespace(*start))) {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start && hala_fem__is_csv_whitespace(*(end - 1u))) {
            --end;
        }
        if (end > start && !hala_fem__csv_contains_token(*io_csv, start, (size_t)(end - start))) {
            status = hala_fem__append_csv_token(io_csv, start, (size_t)(end - start));
            if (status != HALA_OK) {
                return status;
            }
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return HALA_OK;
}

static size_t hala_fem__csv_token_count(const char* csv)
{
    const char* cursor;
    size_t count = 0u;
    if (csv == NULL || csv[0] == '\0') {
        return 0u;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        while (*start != '\0' && (*start == ',' || hala_fem__is_csv_whitespace(*start))) {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start && hala_fem__is_csv_whitespace(*(end - 1u))) {
            --end;
        }
        if (end > start) {
            ++count;
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return count;
}

static bool hala_fem__append_csv_token_to_buffer(
    char* buffer,
    size_t buffer_size,
    const char* token,
    size_t token_len)
{
    size_t current_len;
    size_t required_len;
    if (buffer == NULL || buffer_size == 0u || token == NULL || token_len == 0u) {
        return false;
    }
    current_len = strlen(buffer);
    required_len = current_len + token_len + 1u;
    if (current_len > 0u) {
        ++required_len;
    }
    if (required_len > buffer_size) {
        return false;
    }
    if (current_len > 0u) {
        buffer[current_len] = ',';
        memcpy(buffer + current_len + 1u, token, token_len);
        buffer[current_len + 1u + token_len] = '\0';
    } else {
        memcpy(buffer, token, token_len);
        buffer[token_len] = '\0';
    }
    return true;
}

static bool hala_fem__merge_csv_tokens_into_buffer(char* buffer, size_t buffer_size, const char* csv)
{
    const char* cursor;
    if (buffer == NULL || buffer_size == 0u) {
        return false;
    }
    if (csv == NULL || csv[0] == '\0') {
        return true;
    }
    cursor = csv;
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        while (*start != '\0' && (*start == ',' || hala_fem__is_csv_whitespace(*start))) {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start && hala_fem__is_csv_whitespace(*(end - 1u))) {
            --end;
        }
        if (end > start && !hala_fem__csv_contains_token(buffer, start, (size_t)(end - start))) {
            if (!hala_fem__append_csv_token_to_buffer(
                    buffer,
                    buffer_size,
                    start,
                    (size_t)(end - start))) {
                return false;
            }
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return true;
}

static void hala_fem__free_owned_string_list(char** values, size_t count)
{
    size_t index;
    if (values == NULL) {
        return;
    }
    for (index = 0u; index < count; ++index) {
        hala_free(values[index]);
    }
    hala_free(values);
}

static hala_status_t hala_fem__append_owned_string(char*** io_values, size_t* io_count, char* value)
{
    char** grown;
    if (io_values == NULL || io_count == NULL || value == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    grown = (char**)hala_realloc(*io_values, (*io_count + 1u) * sizeof(char*));
    if (grown == NULL) {
        return HALA_ERR_ALLOC;
    }
    grown[*io_count] = value;
    *io_values = grown;
    *io_count += 1u;
    return HALA_OK;
}

static hala_status_t hala_fem__duplicate_prefixed_string(
    const char* prefix,
    const char* suffix,
    char** out_text)
{
    const size_t prefix_len = (prefix != NULL) ? strlen(prefix) : 0u;
    const size_t suffix_len = (suffix != NULL) ? strlen(suffix) : 0u;
    char* result;
    if (prefix == NULL || suffix == NULL || out_text == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_text = NULL;
    result = (char*)hala_alloc(prefix_len + suffix_len + 1u);
    if (result == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (prefix_len > 0u) {
        memcpy(result, prefix, prefix_len);
    }
    if (suffix_len > 0u) {
        memcpy(result + prefix_len, suffix, suffix_len);
    }
    result[prefix_len + suffix_len] = '\0';
    *out_text = result;
    return HALA_OK;
}

static hala_status_t hala_fem__path_join(const char* base, const char* tail, char** out_path)
{
    size_t base_len;
    size_t tail_len;
    size_t offset = 0u;
    char* result;
    if (out_path == NULL || tail == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
    if (base == NULL || base[0] == '\0') {
        base = ".";
    }
    while (*tail != '\0' && hala_fem__is_path_separator(*tail)) {
        ++tail;
    }
    base_len = strlen(base);
    while (base_len > 0u && hala_fem__is_path_separator(base[base_len - 1u])) {
        --base_len;
    }
    tail_len = strlen(tail);
    result = (char*)hala_alloc(base_len + ((base_len > 0u && tail_len > 0u) ? 1u : 0u) + tail_len + 1u);
    if (result == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (base_len > 0u) {
        memcpy(result + offset, base, base_len);
        offset += base_len;
    }
    if (offset > 0u && tail_len > 0u) {
        result[offset++] = '/';
    }
    if (tail_len > 0u) {
        memcpy(result + offset, tail, tail_len);
        offset += tail_len;
    }
    result[offset] = '\0';
    *out_path = result;
    return HALA_OK;
}

static bool hala_fem__file_exists(const char* path)
{
    FILE* file;
    if (path == NULL || path[0] == '\0') {
        return false;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

static bool hala_fem__directory_exists(const char* path)
{
    if (path == NULL || path[0] == '\0') {
        return false;
    }
#ifdef HALA_WINDOWS
    {
        struct _stat info;
        if (_stat(path, &info) != 0) {
            return false;
        }
        return (info.st_mode & _S_IFDIR) != 0;
    }
#else
    {
        struct stat info;
        if (stat(path, &info) != 0) {
            return false;
        }
        return S_ISDIR(info.st_mode) != 0;
    }
#endif
}

static int hala_fem__mkdir(const char* path)
{
#ifdef HALA_WINDOWS
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static hala_status_t hala_fem__ensure_directory(const char* path)
{
    char* buffer;
    size_t length;
    size_t index;
    if (path == NULL || path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fem__directory_exists(path)) {
        return HALA_OK;
    }
    if (hala_fem__duplicate_string(path, &buffer) != HALA_OK) {
        return HALA_ERR_ALLOC;
    }
    length = strlen(buffer);
    while (length > 0u && hala_fem__is_path_separator(buffer[length - 1u])) {
        buffer[--length] = '\0';
    }
    for (index = 0u; index < length; ++index) {
        int mkdir_result;
        char saved;
        if (!hala_fem__is_path_separator(buffer[index])) {
            continue;
        }
        if (index == 0u) {
            continue;
        }
#ifdef HALA_WINDOWS
        if (index == 2u && buffer[1] == ':') {
            continue;
        }
#endif
        saved = buffer[index];
        buffer[index] = '\0';
        if (buffer[0] != '\0' && !hala_fem__directory_exists(buffer)) {
            mkdir_result = hala_fem__mkdir(buffer);
            if (mkdir_result != 0 && errno != EEXIST) {
                hala_free(buffer);
                return (hala_status_t)HALA_ERR_IO;
            }
        }
        buffer[index] = saved;
    }
    if (!hala_fem__directory_exists(buffer)) {
        const int mkdir_result = hala_fem__mkdir(buffer);
        if (mkdir_result != 0 && errno != EEXIST) {
            hala_free(buffer);
            return (hala_status_t)HALA_ERR_IO;
        }
    }
    hala_free(buffer);
    return HALA_OK;
}

static hala_status_t hala_fem__ensure_parent_directory(const char* path)
{
    const char* cursor;
    const char* separator = NULL;
    char* parent;
    size_t length;
    hala_status_t status;
    if (path == NULL || path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    for (cursor = path; *cursor != '\0'; ++cursor) {
        if (hala_fem__is_path_separator(*cursor)) {
            separator = cursor;
        }
    }
    if (separator == NULL) {
        return HALA_OK;
    }
    length = (size_t)(separator - path);
    if (length == 0u) {
        return HALA_OK;
    }
    parent = (char*)hala_alloc(length + 1u);
    if (parent == NULL) {
        return HALA_ERR_ALLOC;
    }
    memcpy(parent, path, length);
    parent[length] = '\0';
    status = hala_fem__ensure_directory(parent);
    hala_free(parent);
    return status;
}

static hala_status_t hala_fem__read_text_file(const char* path, char** out_data, size_t* out_len)
{
    FILE* file;
    long file_size;
    char* buffer;
    size_t read_size;
    if (path == NULL || out_data == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    if (out_len != NULL) {
        *out_len = 0u;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size = ftell(file);
    if (file_size < 0L) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer = (char*)hala_alloc((size_t)file_size + 1u);
    if (buffer == NULL) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    read_size = fread(buffer, 1u, (size_t)file_size, file);
    fclose(file);
    if (read_size != (size_t)file_size) {
        hala_free(buffer);
        return (hala_status_t)HALA_ERR_IO;
    }
    buffer[read_size] = '\0';
    *out_data = buffer;
    if (out_len != NULL) {
        *out_len = read_size;
    }
    return HALA_OK;
}

static hala_status_t hala_fem__write_text_file(const char* path, const char* data, size_t len)
{
    FILE* file;
    size_t written;
    hala_status_t status;
    if (path == NULL || (data == NULL && len > 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__ensure_parent_directory(path);
    if (status != HALA_OK) {
        return status;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    written = fwrite(data, 1u, len, file);
    fclose(file);
    return (written == len) ? HALA_OK : (hala_status_t)HALA_ERR_IO;
}

static const hala_fem_formal_asset_descriptor_t* hala_fem__formal_file_asset_lookup(
    const char* asset_id_or_path)
{
    size_t index;
    if (asset_id_or_path == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = g_hala_fem_formal_file_assets[index];
        const char* relative_path = hala_fem__relative_file_asset_path(descriptor->file_asset);
        const char* basename = hala_fem__path_basename(descriptor->file_asset);
        if (strcmp(descriptor->asset_id, asset_id_or_path) == 0) {
            return descriptor;
        }
        if (descriptor->file_asset != NULL && hala_fem__path_equals(descriptor->file_asset, asset_id_or_path)) {
            return descriptor;
        }
        if (relative_path != NULL && hala_fem__path_equals(relative_path, asset_id_or_path)) {
            return descriptor;
        }
        if (basename != NULL && strcmp(basename, asset_id_or_path) == 0) {
            return descriptor;
        }
        if (descriptor->logical_asset != NULL && strcmp(descriptor->logical_asset, asset_id_or_path) == 0) {
            return descriptor;
        }
    }
    return NULL;
}

static hala_status_t hala_fem__resolve_existing_formal_file_asset_path(
    const hala_fem_formal_asset_descriptor_t* descriptor,
    const char* root,
    char** out_path)
{
    const char* relative_path;
    char* candidate = NULL;
    hala_status_t status;
    if (descriptor == NULL || out_path == NULL || descriptor->file_asset == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
    relative_path = hala_fem__relative_file_asset_path(descriptor->file_asset);
    if (root != NULL && root[0] != '\0') {
        status = hala_fem__path_join(root, descriptor->file_asset, &candidate);
        if (status != HALA_OK) {
            return status;
        }
        if (hala_fem__file_exists(candidate)) {
            *out_path = candidate;
            return HALA_OK;
        }
        hala_free(candidate);
        candidate = NULL;
        status = hala_fem__path_join(root, relative_path, &candidate);
        if (status != HALA_OK) {
            return status;
        }
        if (hala_fem__file_exists(candidate)) {
            *out_path = candidate;
            return HALA_OK;
        }
        hala_free(candidate);
        candidate = NULL;
    }
    if (hala_fem__file_exists(descriptor->file_asset)) {
        return hala_fem__duplicate_string(descriptor->file_asset, out_path);
    }
    if (relative_path != NULL && hala_fem__file_exists(relative_path)) {
        return hala_fem__duplicate_string(relative_path, out_path);
    }
    return (hala_status_t)HALA_ERR_IO;
}

static hala_status_t hala_fem__resolve_output_formal_file_asset_path(
    const hala_fem_formal_asset_descriptor_t* descriptor,
    const char* root_directory,
    char** out_path)
{
    const char* base_root = (root_directory != NULL && root_directory[0] != '\0') ? root_directory : ".";
    const char* target_tail = descriptor->file_asset;
    const char* relative_path;
    char* assets_dir = NULL;
    char* workspace_dir = NULL;
    hala_status_t status;
    if (descriptor == NULL || out_path == NULL || descriptor->file_asset == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    relative_path = hala_fem__relative_file_asset_path(descriptor->file_asset);
    if (root_directory != NULL && root_directory[0] != '\0') {
        status = hala_fem__path_join(base_root, "assets", &assets_dir);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_fem__path_join(base_root, "workspace_entry", &workspace_dir);
        if (status != HALA_OK) {
            hala_free(assets_dir);
            return status;
        }
        if (hala_fem__directory_exists(assets_dir) && hala_fem__directory_exists(workspace_dir)) {
            target_tail = relative_path;
        }
        hala_free(assets_dir);
        hala_free(workspace_dir);
    }
    return hala_fem__path_join(base_root, target_tail, out_path);
}

static hala_status_t hala_fem__canonicalize_existing_path(const char* path, char** out_path)
{
    if (path == NULL || out_path == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_path = NULL;
#ifdef HALA_WINDOWS
    {
        char buffer[4096];
        if (_fullpath(buffer, path, sizeof(buffer)) != NULL) {
            return hala_fem__duplicate_string(buffer, out_path);
        }
    }
#else
    {
        char buffer[4096];
        if (realpath(path, buffer) != NULL) {
            return hala_fem__duplicate_string(buffer, out_path);
        }
    }
#endif
    return hala_fem__duplicate_string(path, out_path);
}

static hala_status_t hala_fem__resolve_output_asset_root(
    const char* root_directory,
    char** out_root)
{
    char* assets_dir = NULL;
    char* workspace_dir = NULL;
    hala_status_t status;
    if (out_root == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_root = NULL;
    if (root_directory == NULL || root_directory[0] == '\0') {
        return hala_fem__duplicate_string("rsrc/hala-fem", out_root);
    }
    status = hala_fem__path_join(root_directory, "assets", &assets_dir);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_fem__path_join(root_directory, "workspace_entry", &workspace_dir);
    if (status != HALA_OK) {
        hala_free(assets_dir);
        return status;
    }
    if (hala_fem__directory_exists(assets_dir) && hala_fem__directory_exists(workspace_dir)) {
        status = hala_fem__duplicate_string(root_directory, out_root);
    } else {
        status = hala_fem__path_join(root_directory, "rsrc/hala-fem", out_root);
    }
    hala_free(assets_dir);
    hala_free(workspace_dir);
    return status;
}

static hala_status_t hala_fem__collect_written_foundation_assets(
    const char* root_directory,
    char*** out_paths,
    size_t* out_count)
{
    char** paths = NULL;
    size_t count = 0u;
    size_t index;
    hala_status_t status = HALA_OK;
    if (out_paths == NULL || out_count == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_paths = NULL;
    *out_count = 0u;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = g_hala_fem_formal_file_assets[index];
        char* output_path = NULL;
        char* canonical_path = NULL;
        status = hala_fem_formal_file_asset_write(descriptor->asset_id, root_directory);
        if (status != HALA_OK) {
            break;
        }
        status = hala_fem__resolve_output_formal_file_asset_path(
            descriptor,
            root_directory,
            &output_path
        );
        if (status != HALA_OK) {
            break;
        }
        status = hala_fem__canonicalize_existing_path(output_path, &canonical_path);
        hala_free(output_path);
        output_path = NULL;
        if (status != HALA_OK) {
            break;
        }
        status = hala_fem__append_owned_string(&paths, &count, canonical_path);
        if (status != HALA_OK) {
            hala_free(canonical_path);
            break;
        }
    }
    if (status != HALA_OK) {
        hala_fem__free_owned_string_list(paths, count);
        return status;
    }
    *out_paths = paths;
    *out_count = count;
    return HALA_OK;
}

static const char* hala_fem__string_at(const char* const* values, size_t count, size_t index)
{
    if (index >= count) {
        return NULL;
    }
    return values[index];
}

static const void* hala_fem__struct_at(const void* values, size_t stride, size_t count, size_t index)
{
    if (index >= count) {
        return NULL;
    }
    return (const uint8_t*)values + (stride * index);
}

static const void* hala_fem__struct_ptr_at(const void* const* values, size_t count, size_t index)
{
    if (index >= count) {
        return NULL;
    }
    return values[index];
}

static bool hala_fem__acceptance_metric_value(const char* metric_id, double* value)
{
    if (metric_id == NULL || value == NULL) {
        return false;
    }
    if (strcmp(metric_id, "formal_object_coverage_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.formal_object_coverage_ratio;
        return true;
    }
    if (strcmp(metric_id, "workflow_coverage_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.workflow_coverage_ratio;
        return true;
    }
    if (strcmp(metric_id, "public_task_sheet_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.public_task_sheet_ratio;
        return true;
    }
    if (strcmp(metric_id, "public_acceptance_case_pass_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.public_acceptance_case_pass_ratio;
        return true;
    }
    if (strcmp(metric_id, "solver_residual_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.solver_residual_ratio;
        return true;
    }
    if (strcmp(metric_id, "reference_error_ratio") == 0) {
        *value = g_hala_fem_acceptance_report.reference_error_ratio;
        return true;
    }
    if (strcmp(metric_id, "condition_estimate") == 0) {
        *value = g_hala_fem_acceptance_report.condition_estimate;
        return true;
    }
    if (strcmp(metric_id, "peak_storage_bytes_per_dof") == 0) {
        *value = g_hala_fem_acceptance_report.peak_storage_bytes_per_dof;
        return true;
    }
    return false;
}

static bool hala_fem__comparator_passes(const char* comparator, double observed, double threshold)
{
    if (comparator == NULL) {
        return false;
    }
    if (strcmp(comparator, ">=") == 0) {
        return observed >= threshold;
    }
    if (strcmp(comparator, "<=") == 0) {
        return observed <= threshold;
    }
    return false;
}

static size_t hala_fem__total_constraint_record_count(void)
{
    size_t sample_index;
    size_t total = 0u;
    for (sample_index = 0u; sample_index < HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples); ++sample_index) {
        total += g_hala_fem_regression_samples[sample_index].constraint_record_count;
    }
    return total;
}

static size_t hala_fem__find_sample_index(const char* sample_identifier)
{
    size_t index;
    if (sample_identifier == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples); ++index) {
        const hala_fem_regression_sample_t* sample = &g_hala_fem_regression_samples[index];
        if (strcmp(sample->sample_id, sample_identifier) == 0) {
            return index;
        }
        if (sample->pack_id != NULL && strcmp(sample->pack_id, sample_identifier) == 0) {
            return index;
        }
        if (sample->asset_path != NULL
            && hala_fem__path_equals(sample->asset_path, sample_identifier)) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_task_index(const char* task_id)
{
    size_t index;
    if (task_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet); ++index) {
        if (strcmp(g_hala_fem_task_sheet[index].task_id, task_id) == 0) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_acceptance_case_index(const char* case_id)
{
    size_t index;
    if (case_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_cases); ++index) {
        if (strcmp(g_hala_fem_acceptance_cases[index].case_id, case_id) == 0) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_result_object_pack_index(const char* sample_or_pack_id)
{
    size_t index;
    if (sample_or_pack_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_result_object_packs); ++index) {
        const hala_fem_result_object_pack_t* pack = &g_hala_fem_result_object_packs[index];
        if (strcmp(pack->sample_id, sample_or_pack_id) == 0
            || strcmp(pack->pack_id, sample_or_pack_id) == 0
            || (pack->asset_path != NULL
                && hala_fem__path_equals(pack->asset_path, sample_or_pack_id))) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_assembly_solve_cache_pack_index(const char* sample_or_pack_id)
{
    size_t index;
    if (sample_or_pack_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_solve_cache_packs); ++index) {
        const hala_fem_assembly_solve_cache_pack_t* pack = &g_hala_fem_assembly_solve_cache_packs[index];
        if (strcmp(pack->sample_id, sample_or_pack_id) == 0
            || strcmp(pack->pack_id, sample_or_pack_id) == 0
            || (pack->asset_path != NULL
                && hala_fem__path_equals(pack->asset_path, sample_or_pack_id))) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_acceptance_gate_evaluation_index(const char* gate_id)
{
    size_t index;
    if (gate_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gate_evaluations); ++index) {
        if (strcmp(g_hala_fem_acceptance_gate_evaluations[index].gate_id, gate_id) == 0) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_acceptance_evaluation_index(const char* case_id)
{
    size_t index;
    if (case_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_evaluations); ++index) {
        const hala_fem_acceptance_case_t* acceptance_case = g_hala_fem_acceptance_evaluations[index].acceptance_case;
        if (acceptance_case != NULL && strcmp(acceptance_case->case_id, case_id) == 0) {
            return index;
        }
    }
    return (size_t)-1;
}

static size_t hala_fem__find_public_workflow_entry_index(const char* identifier)
{
    size_t index;
    if (identifier == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        const hala_fem_public_workflow_entry_t* entry = &g_hala_fem_public_workflow_entries[index];
        if (strcmp(entry->entry_id, identifier) == 0) {
            return index;
        }
        if (entry->task_sheet_entry != NULL
            && strcmp(entry->task_sheet_entry->task_id, identifier) == 0) {
            return index;
        }
        if (entry->acceptance_case != NULL
            && strcmp(entry->acceptance_case->case_id, identifier) == 0) {
            return index;
        }
        if (entry->regression_sample != NULL
            && (strcmp(entry->regression_sample->sample_id, identifier) == 0
                || (entry->regression_sample->pack_id != NULL
                    && strcmp(entry->regression_sample->pack_id, identifier) == 0)
                || (entry->regression_sample->asset_path != NULL
                    && hala_fem__path_equals(entry->regression_sample->asset_path, identifier)))) {
            return index;
        }
        if (entry->result_object_pack != NULL) {
            if (strcmp(entry->result_object_pack->pack_id, identifier) == 0
                || strcmp(entry->result_object_pack->sample_id, identifier) == 0
                || hala_fem__path_equals(entry->result_object_pack->asset_path, identifier)) {
                return index;
            }
        }
        if (entry->cache_pack != NULL) {
            if (strcmp(entry->cache_pack->pack_id, identifier) == 0
                || strcmp(entry->cache_pack->sample_id, identifier) == 0
                || hala_fem__path_equals(entry->cache_pack->asset_path, identifier)) {
                return index;
            }
        }
    }
    return (size_t)-1;
}

static const hala_fem_regression_sample_t* hala_fem__resolve_regression_sample(
    const char* identifier)
{
    const hala_fem_regression_sample_t* sample = hala_fem_regression_sample_find(identifier);
    if (sample != NULL) {
        return sample;
    }
    {
        const hala_fem_public_workflow_entry_t* entry =
            hala_fem_public_workflow_entry_find(identifier);
        if (entry != NULL) {
            return entry->regression_sample;
        }
    }
    return NULL;
}

static const hala_fem_result_object_pack_t* hala_fem__resolve_result_object_pack(
    const char* identifier)
{
    const hala_fem_result_object_pack_t* pack = hala_fem_result_object_pack_find(identifier);
    if (pack != NULL) {
        return pack;
    }
    {
        const hala_fem_regression_sample_t* sample = hala_fem_regression_sample_find(identifier);
        if (sample != NULL) {
            return hala_fem_result_object_pack_find(sample->sample_id);
        }
    }
    {
        const hala_fem_public_workflow_entry_t* entry =
            hala_fem_public_workflow_entry_find(identifier);
        if (entry != NULL) {
            return entry->result_object_pack;
        }
    }
    return NULL;
}

static const hala_fem_assembly_solve_cache_pack_t* hala_fem__resolve_assembly_solve_cache_pack(
    const char* identifier)
{
    const hala_fem_assembly_solve_cache_pack_t* pack =
        hala_fem_assembly_solve_cache_pack_find(identifier);
    if (pack != NULL) {
        return pack;
    }
    {
        const hala_fem_regression_sample_t* sample = hala_fem_regression_sample_find(identifier);
        if (sample != NULL) {
            return hala_fem_assembly_solve_cache_pack_find(sample->sample_id);
        }
    }
    {
        const hala_fem_public_workflow_entry_t* entry =
            hala_fem_public_workflow_entry_find(identifier);
        if (entry != NULL) {
            return entry->cache_pack;
        }
    }
    return NULL;
}

static bool hala_fem__csv_contains_literal(const char* csv, const char* token)
{
    return token != NULL && hala_fem__csv_contains_token(csv, token, strlen(token));
}

static const char* hala_fem__constraint_kind_boundary_channel(hala_fem_constraint_kind_t kind)
{
    switch (kind) {
        case HALA_FEM_CONSTRAINT_DIRICHLET:
            return "dirichlet";
        case HALA_FEM_CONSTRAINT_NEUMANN:
            return "neumann";
        case HALA_FEM_CONSTRAINT_ROBIN:
            return "robin";
        case HALA_FEM_CONSTRAINT_DEFAULT_NATURAL:
            return "default_natural";
        default:
            return NULL;
    }
}

static bool hala_fem__weak_form_terms_all_have_diagnostic_tag(
    const hala_fem_weak_form_object_t* weak_form,
    const char* tag)
{
    size_t index;
    if (weak_form == NULL || tag == NULL || weak_form->term_sequence == NULL
        || weak_form->term_count == 0u) {
        return false;
    }
    for (index = 0u; index < weak_form->term_count; ++index) {
        if (!hala_fem__csv_contains_literal(
                weak_form->term_sequence[index].diagnostic_tags_csv,
                tag)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__weak_form_terms_any_have_diagnostic_tag(
    const hala_fem_weak_form_object_t* weak_form,
    const char* tag)
{
    size_t index;
    if (weak_form == NULL || tag == NULL || weak_form->term_sequence == NULL
        || weak_form->term_count == 0u) {
        return false;
    }
    for (index = 0u; index < weak_form->term_count; ++index) {
        if (hala_fem__csv_contains_literal(
                weak_form->term_sequence[index].diagnostic_tags_csv,
                tag)) {
            return true;
        }
    }
    return false;
}

static bool hala_fem__constraint_records_all_have_diagnostic_tag(
    const hala_fem_constraint_record_t* records,
    size_t record_count,
    const char* tag)
{
    size_t index;
    if (records == NULL || record_count == 0u || tag == NULL) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        if (!hala_fem__csv_contains_literal(records[index].diagnostic_tags_csv, tag)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__constraint_records_any_have_diagnostic_tag(
    const hala_fem_constraint_record_t* records,
    size_t record_count,
    const char* tag)
{
    size_t index;
    if (records == NULL || record_count == 0u || tag == NULL) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        if (hala_fem__csv_contains_literal(records[index].diagnostic_tags_csv, tag)) {
            return true;
        }
    }
    return false;
}

static bool hala_fem__constraint_record_channels_declared(
    const hala_fem_weak_form_object_t* weak_form,
    const hala_fem_constraint_record_t* records,
    size_t record_count)
{
    size_t index;
    if (weak_form == NULL || records == NULL || record_count == 0u) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        const char* channel = hala_fem__constraint_kind_boundary_channel(
            records[index].constraint_kind);
        if (channel == NULL
            || !hala_fem__csv_contains_literal(weak_form->boundary_channels_csv, channel)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__constraint_record_fields_resolve(
    const hala_fem_weak_form_object_t* weak_form,
    const hala_fem_constraint_record_t* records,
    size_t record_count)
{
    size_t index;
    if (weak_form == NULL || records == NULL || record_count == 0u) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        if (!hala_fem__csv_contains_literal(
                weak_form->unknown_fields_csv,
                records[index].target_field)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__constraint_record_workflows_resolve(
    const hala_fem_weak_form_object_t* weak_form,
    const hala_fem_constraint_record_t* records,
    size_t record_count)
{
    size_t index;
    if (weak_form == NULL || records == NULL || record_count == 0u) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        if (!hala_fem__csv_contains_literal(
                weak_form->workflow_ids_csv,
                records[index].workflow_id)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__constraint_record_weak_form_ids_match(
    const hala_fem_weak_form_object_t* weak_form,
    const hala_fem_constraint_record_t* records,
    size_t record_count)
{
    size_t index;
    if (weak_form == NULL || weak_form->object_id == NULL || records == NULL
        || record_count == 0u) {
        return false;
    }
    for (index = 0u; index < record_count; ++index) {
        if (records[index].weak_form_id == NULL
            || strcmp(records[index].weak_form_id, weak_form->object_id) != 0) {
            return false;
        }
    }
    return true;
}

static hala_status_t hala_fem__validate_loaded_formal_asset(
    const char* asset_path,
    const char* root)
{
    if (asset_path == NULL || asset_path[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_fem_validate_formal_asset(asset_path, root);
}

static size_t hala_fem__find_capability_contract_index(const char* capability_id)
{
    size_t index;
    if (capability_id == NULL) {
        return (size_t)-1;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts); ++index) {
        if (strcmp(g_hala_fem_capability_contracts[index].capability_id, capability_id) == 0) {
            return index;
        }
    }
    return (size_t)-1;
}

static bool hala_fem__asset_reference_resolves(const char* asset_reference)
{
    size_t index;
    if (asset_reference == NULL || asset_reference[0] == '\0') {
        return false;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = &g_hala_fem_formal_asset_descriptors[index];
        const char* relative_path = hala_fem__relative_file_asset_path(descriptor->file_asset);
        const char* basename = hala_fem__path_basename(descriptor->file_asset);
        if (strcmp(descriptor->asset_id, asset_reference) == 0) {
            return true;
        }
        if (descriptor->file_asset != NULL && hala_fem__path_equals(descriptor->file_asset, asset_reference)) {
            return true;
        }
        if (relative_path != NULL && hala_fem__path_equals(relative_path, asset_reference)) {
            return true;
        }
        if (basename != NULL && strcmp(basename, asset_reference) == 0) {
            return true;
        }
        if (descriptor->logical_asset != NULL && strcmp(descriptor->logical_asset, asset_reference) == 0) {
            return true;
        }
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_catalog); ++index) {
        if (strcmp(g_hala_fem_formal_asset_catalog[index], asset_reference) == 0
            || hala_fem__path_equals(g_hala_fem_formal_asset_catalog[index], asset_reference)) {
            return true;
        }
    }
    return false;
}

static void hala_fem__summarize_evidence_assets(
    const char* evidence_assets_csv,
    size_t* out_total,
    size_t* out_missing,
    char* missing_csv,
    size_t missing_csv_size)
{
    const char* cursor;
    size_t total = 0u;
    size_t missing = 0u;
    if (missing_csv != NULL && missing_csv_size > 0u) {
        missing_csv[0] = '\0';
    }
    if (evidence_assets_csv == NULL || evidence_assets_csv[0] == '\0') {
        if (out_total != NULL) {
            *out_total = 0u;
        }
        if (out_missing != NULL) {
            *out_missing = 0u;
        }
        return;
    }
    cursor = evidence_assets_csv;
    while (*cursor != '\0') {
        const char* start = cursor;
        const char* end;
        char token[512];
        size_t token_len;

        while (*start != '\0' && (*start == ',' || hala_fem__is_csv_whitespace(*start))) {
            ++start;
        }
        end = start;
        while (*end != '\0' && *end != ',') {
            ++end;
        }
        while (end > start && hala_fem__is_csv_whitespace(*(end - 1u))) {
            --end;
        }
        token_len = (size_t)(end - start);
        if (token_len > 0u) {
            ++total;
            if (token_len >= sizeof(token)) {
                ++missing;
            } else {
                memcpy(token, start, token_len);
                token[token_len] = '\0';
                if (!hala_fem__asset_reference_resolves(token)) {
                    ++missing;
                    if (missing_csv != NULL && missing_csv_size > 0u) {
                        (void)hala_fem__merge_csv_tokens_into_buffer(
                            missing_csv,
                            missing_csv_size,
                            token
                        );
                    }
                }
            }
        }
        cursor = end;
        if (*cursor == ',') {
            ++cursor;
        }
    }
    if (out_total != NULL) {
        *out_total = total;
    }
    if (out_missing != NULL) {
        *out_missing = missing;
    }
}

static bool hala_fem__all_acceptance_evaluations_passed(void)
{
    size_t index;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_evaluations); ++index) {
        if (!g_hala_fem_acceptance_evaluations[index].passed) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__public_workflow_is_self_hosted(const hala_fem_public_workflow_entry_t* entry)
{
    const hala_fem_regression_sample_t* sample;
    size_t index;
    if (entry == NULL
        || entry->task_sheet_entry == NULL
        || entry->regression_sample == NULL
        || entry->result_object_pack == NULL
        || entry->cache_pack == NULL
        || entry->workspace_entry == NULL) {
        return false;
    }
    sample = entry->regression_sample;
    if (sample->weak_form_object == NULL
        || sample->formulation_archive == NULL
        || sample->interpretation_report == NULL
        || !hala_fem__asset_reference_resolves(entry->task_sheet_entry->asset_path)
        || !hala_fem__asset_reference_resolves(entry->result_object_pack->asset_path)
        || !hala_fem__asset_reference_resolves(entry->cache_pack->asset_path)
        || !hala_fem__asset_reference_resolves(entry->workspace_entry->asset_path)
        || !hala_fem__asset_reference_resolves(sample->asset_path)
        || !hala_fem__asset_reference_resolves(sample->result_asset_path)
        || !hala_fem__asset_reference_resolves(sample->cache_asset_path)
        || !hala_fem__asset_reference_resolves(sample->weak_form_object->asset_path)
        || !hala_fem__asset_reference_resolves(sample->formulation_archive->asset_path)
        || !hala_fem__asset_reference_resolves(sample->interpretation_report->asset_path)) {
        return false;
    }
    for (index = 0u; index < sample->constraint_record_count; ++index) {
        if (!hala_fem__asset_reference_resolves(sample->constraint_records[index].asset_path)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__all_public_workflows_ready_for_first_usable(void)
{
    size_t index;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        if (!g_hala_fem_public_workflow_entries[index].ready_for_first_usable) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__all_public_workflows_bridge_free(void)
{
    size_t index;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        if (!g_hala_fem_public_workflow_entries[index].bridge_free) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__all_public_workflows_self_hosted(void)
{
    size_t index;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        if (!hala_fem__public_workflow_is_self_hosted(&g_hala_fem_public_workflow_entries[index])) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__all_public_interpretation_reports_ready(void)
{
    size_t index;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        const hala_fem_regression_sample_t* sample =
            g_hala_fem_public_workflow_entries[index].regression_sample;
        if (sample == NULL
            || sample->interpretation_report == NULL
            || !sample->interpretation_report->accepted
            || !hala_fem__asset_reference_resolves(sample->interpretation_report->asset_path)) {
            return false;
        }
    }
    return true;
}

static bool hala_fem__public_execution_route_adopted(const char* route)
{
    size_t index;
    if (route == NULL || route[0] == '\0') {
        return false;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries); ++index) {
        const hala_fem_public_workflow_entry_t* entry = &g_hala_fem_public_workflow_entries[index];
        if ((entry->execution_route != NULL && strcmp(entry->execution_route, route) == 0)
            || (entry->cache_pack != NULL && entry->cache_pack->hardware_lane != NULL
                && strcmp(entry->cache_pack->hardware_lane, route) == 0)
            || (entry->regression_sample != NULL
                && entry->regression_sample->formulation_archive != NULL
                && entry->regression_sample->formulation_archive->assembly_route != NULL
                && strcmp(entry->regression_sample->formulation_archive->assembly_route, route) == 0)) {
            return true;
        }
    }
    return false;
}

static const char* hala_fem__promotion_route_for_capability(const char* capability_id)
{
    if (capability_id == NULL) {
        return NULL;
    }
    if (strcmp(capability_id, "avx2_element_integration_batch_evaluation") == 0) {
        return "avx2_element_integration_batch";
    }
    if (strcmp(capability_id, "avx512_assembly_and_sparse_solver_evaluation") == 0) {
        return "avx512_assembly_sparse_batch";
    }
    if (strcmp(capability_id, "cuda_element_integration_and_postprocess_evaluation") == 0) {
        return "cuda_element_integration_postprocess";
    }
    return NULL;
}

static hala_fem__capability_promotion_status_storage_t* hala_fem__capability_promotion_status_storage(
    void)
{
    static hala_fem__capability_promotion_status_storage_t
        s_storage[HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules)];
    return s_storage;
}

static hala_fem__first_usable_readiness_storage_t* hala_fem__first_usable_readiness_storage(void)
{
    static hala_fem__first_usable_readiness_storage_t s_storage;
    return &s_storage;
}

static void hala_fem__evaluate_capability_promotion_status(
    hala_fem__capability_promotion_status_storage_t* storage,
    const hala_fem_capability_contract_t* contract,
    const hala_fem_capability_promotion_rule_t* rule)
{
    const bool acceptance_ready = g_hala_fem_acceptance_report.accepted
        && hala_fem__all_acceptance_evaluations_passed();
    const bool public_workflows_ready = hala_fem__all_public_workflows_ready_for_first_usable();
    const bool public_workflows_bridge_free = hala_fem__all_public_workflows_bridge_free();
    const bool public_workflows_self_hosted = hala_fem__all_public_workflows_self_hosted();
    const bool interpretation_reports_ready = hala_fem__all_public_interpretation_reports_ready();
    const char* promoted_route;

    if (storage == NULL || rule == NULL) {
        return;
    }

    memset(storage, 0, sizeof(*storage));
    storage->status.capability_contract = contract;
    storage->status.promotion_rule = rule;
    storage->status.status = "blocked";
    storage->status.missing_evidence_assets_csv = storage->missing_evidence_assets_csv;
    storage->status.blocking_bridge_ids_csv = storage->blocking_bridge_ids_csv;
    storage->status.blocking_reasons_csv = storage->blocking_reasons_csv;

    hala_fem__summarize_evidence_assets(
        rule->evidence_assets_csv,
        &storage->status.evidence_asset_count,
        &storage->status.missing_evidence_asset_count,
        storage->missing_evidence_assets_csv,
        sizeof(storage->missing_evidence_assets_csv)
    );
    if (storage->status.missing_evidence_asset_count > 0u) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "evidence_assets"
        );
    }

    if (strcmp(rule->capability_id, "comsol_workflow_migration_reference") == 0) {
        if (!g_hala_fem_acceptance_report.accepted) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "foundation_freeze,acceptance_gates"
            );
        }
        if (!public_workflows_self_hosted) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "self_hosted_assets"
            );
        }
        if (!public_workflows_ready) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "public_workflows"
            );
        }
        if (!public_workflows_bridge_free) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "external_bridges"
            );
        }
    } else if (strcmp(rule->capability_id, "external_bridge_exit_plan") == 0) {
        if (!public_workflows_self_hosted) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "self_hosted_assets"
            );
        }
        if (!public_workflows_ready) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "public_workflows"
            );
        }
        if (!public_workflows_bridge_free) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "external_bridges"
            );
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_bridge_ids_csv,
                sizeof(storage->blocking_bridge_ids_csv),
                "fenics_runtime_validation_bridge"
            );
        }
    } else if (strcmp(rule->capability_id, "ansys_mechanical_capability_threshold") == 0) {
        if (!acceptance_ready) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "acceptance_gates"
            );
        }
    } else if (strcmp(rule->capability_id, "fenicsx_result_interpretation_threshold") == 0) {
        if (!interpretation_reports_ready || !public_workflows_self_hosted) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "interpretation_reports"
            );
        }
        if (!acceptance_ready) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->blocking_reasons_csv,
                sizeof(storage->blocking_reasons_csv),
                "acceptance_gates"
            );
        }
    } else {
        promoted_route = hala_fem__promotion_route_for_capability(rule->capability_id);
        if (promoted_route != NULL) {
            if (!acceptance_ready) {
                (void)hala_fem__merge_csv_tokens_into_buffer(
                    storage->blocking_reasons_csv,
                    sizeof(storage->blocking_reasons_csv),
                    "acceptance_gates"
                );
            }
            if (!hala_fem__public_execution_route_adopted(promoted_route)) {
                (void)hala_fem__merge_csv_tokens_into_buffer(
                    storage->blocking_reasons_csv,
                    sizeof(storage->blocking_reasons_csv),
                    "hardware_lane_adoption"
                );
            }
        }
    }

    storage->status.blocking_bridge_count =
        hala_fem__csv_token_count(storage->blocking_bridge_ids_csv);
    storage->status.blocking_reason_count =
        hala_fem__csv_token_count(storage->blocking_reasons_csv);
    storage->status.ready_for_promotion =
        storage->status.missing_evidence_asset_count == 0u
        && storage->status.blocking_reason_count == 0u;
    if (storage->status.ready_for_promotion) {
        storage->status.status = "ready";
    }
}

static void hala_fem__ensure_capability_promotion_statuses_initialized(void)
{
    hala_fem__capability_promotion_status_storage_t* storage =
        hala_fem__capability_promotion_status_storage();
    static bool s_initialized = false;
    size_t index;

    if (s_initialized) {
        return;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules); ++index) {
        const hala_fem_capability_promotion_rule_t* rule = &g_hala_fem_capability_promotion_rules[index];
        size_t contract_index = hala_fem__find_capability_contract_index(rule->capability_id);
        const hala_fem_capability_contract_t* contract = NULL;
        if (contract_index != (size_t)-1) {
            contract = &g_hala_fem_capability_contracts[contract_index];
        }
        hala_fem__evaluate_capability_promotion_status(&storage[index], contract, rule);
    }
    s_initialized = true;
}

static void hala_fem__fill_first_usable_readiness_report(
    hala_fem__first_usable_readiness_storage_t* storage)
{
    hala_fem_first_usable_readiness_report_t* report;
    size_t public_workflow_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries);
    size_t ready_public_workflow_count = 0u;
    size_t bridge_free_public_workflow_count = 0u;
    size_t index;

    if (storage == NULL) {
        return;
    }

    hala_fem__ensure_capability_promotion_statuses_initialized();
    memset(storage, 0, sizeof(*storage));
    report = &storage->report;
    report->pending_promotion_capability_ids_csv =
        storage->pending_promotion_capability_ids_csv;
    report->blocking_bridge_ids_csv = storage->blocking_bridge_ids_csv;
    report->blocking_reasons_csv = storage->blocking_reasons_csv;

    for (index = 0u; index < public_workflow_count; ++index) {
        const hala_fem_public_workflow_entry_t* entry = &g_hala_fem_public_workflow_entries[index];
        if (entry->ready_for_first_usable) {
            ++ready_public_workflow_count;
        }
        if (entry->bridge_free) {
            ++bridge_free_public_workflow_count;
        }
    }

    report->report_id = "fem_first_usable_readiness_report";
    report->current_stage = HALA_FEM_STAGE_FOUNDATION_FREEZE;
    report->target_stage = HALA_FEM_STAGE_FIRST_USABLE;
    report->target_stage_focus =
        "replace_with_self_developed_weak_form_entry_before_first_usable_stage";
    report->foundation_ready = g_hala_fem_acceptance_report.accepted;
    report->acceptance_all_passed = hala_fem__all_acceptance_evaluations_passed();
    report->formal_object_coverage_ratio =
        g_hala_fem_acceptance_report.formal_object_coverage_ratio;
    report->workflow_coverage_ratio = g_hala_fem_acceptance_report.workflow_coverage_ratio;
    report->public_acceptance_case_pass_ratio =
        g_hala_fem_acceptance_report.public_acceptance_case_pass_ratio;
    report->public_workflow_count = public_workflow_count;
    report->ready_public_workflow_count = ready_public_workflow_count;
    report->bridge_free_public_workflow_count = bridge_free_public_workflow_count;
    report->public_capability_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities);
    report->internal_validation_capability_count =
        HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities);
    report->deliverable_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables);
    report->integration_target_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_integration_targets);
    report->reference_profile_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_reference_profiles);
    report->hardware_lane_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_hardware_lanes);

    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules); ++index) {
        const hala_fem_capability_promotion_status_t* status =
            &hala_fem__capability_promotion_status_storage()[index].status;
        if (status->promotion_rule == NULL
            || status->promotion_rule->target_stage != HALA_FEM_STAGE_FIRST_USABLE
            || status->ready_for_promotion) {
            continue;
        }
        if (status->capability_contract != NULL) {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->pending_promotion_capability_ids_csv,
                sizeof(storage->pending_promotion_capability_ids_csv),
                status->capability_contract->capability_id
            );
        } else {
            (void)hala_fem__merge_csv_tokens_into_buffer(
                storage->pending_promotion_capability_ids_csv,
                sizeof(storage->pending_promotion_capability_ids_csv),
                status->promotion_rule->capability_id
            );
        }
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_bridge_ids_csv,
            sizeof(storage->blocking_bridge_ids_csv),
            status->blocking_bridge_ids_csv
        );
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            status->blocking_reasons_csv
        );
    }

    report->pending_promotion_capability_count =
        hala_fem__csv_token_count(storage->pending_promotion_capability_ids_csv);
    report->blocking_bridge_count =
        hala_fem__csv_token_count(storage->blocking_bridge_ids_csv);

    if (!report->foundation_ready) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "foundation_freeze"
        );
    }
    if (!report->acceptance_all_passed) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "acceptance_gates"
        );
    }
    if (ready_public_workflow_count != public_workflow_count) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "public_workflows"
        );
    }
    if (bridge_free_public_workflow_count != public_workflow_count) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "external_bridges"
        );
    }
    if (report->pending_promotion_capability_count > 0u) {
        (void)hala_fem__merge_csv_tokens_into_buffer(
            storage->blocking_reasons_csv,
            sizeof(storage->blocking_reasons_csv),
            "pending_promotions"
        );
    }

    report->blocking_reason_count =
        hala_fem__csv_token_count(storage->blocking_reasons_csv);
    if (report->foundation_ready
        && report->acceptance_all_passed
        && ready_public_workflow_count == public_workflow_count
        && bridge_free_public_workflow_count == public_workflow_count
        && report->pending_promotion_capability_count == 0u) {
        report->status = "ready";
    } else {
        report->status = "blocked";
    }
}

static hala_status_t hala_fem__build_public_workflow_run_diagnostic_tags(
    const hala_fem_public_workflow_entry_t* entry,
    bool write_foundation_assets,
    char** out_csv)
{
    char* csv = NULL;
    hala_status_t status = HALA_OK;
    size_t index;
    const hala_fem_regression_sample_t* sample;
    if (entry == NULL || out_csv == NULL || entry->regression_sample == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_csv = NULL;
    sample = entry->regression_sample;
    if (sample->weak_form_object != NULL) {
        status = hala_fem__merge_csv_tokens(&csv, sample->weak_form_object->diagnostic_tags_csv);
        if (status != HALA_OK) {
            goto cleanup;
        }
        for (index = 0u; index < sample->weak_form_object->term_count; ++index) {
            status = hala_fem__merge_csv_tokens(
                &csv,
                sample->weak_form_object->term_sequence[index].diagnostic_tags_csv
            );
            if (status != HALA_OK) {
                goto cleanup;
            }
        }
    }
    for (index = 0u; index < sample->constraint_record_count; ++index) {
        status = hala_fem__merge_csv_tokens(&csv, sample->constraint_records[index].diagnostic_tags_csv);
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (sample->interpretation_report != NULL) {
        status = hala_fem__merge_csv_tokens(&csv, sample->interpretation_report->summary_tags_csv);
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (sample->public_sample) {
        status = hala_fem__merge_csv_tokens(&csv, "public_sample");
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (entry->acceptance_evaluation != NULL && entry->acceptance_evaluation->passed) {
        status = hala_fem__merge_csv_tokens(&csv, "acceptance_passed");
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (entry->bridge_free) {
        status = hala_fem__merge_csv_tokens(&csv, "bridge_free_route");
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (entry->ready_for_first_usable) {
        status = hala_fem__merge_csv_tokens(&csv, "first_usable_ready");
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    if (write_foundation_assets) {
        status = hala_fem__merge_csv_tokens(&csv, "foundation_assets_materialized");
        if (status != HALA_OK) {
            goto cleanup;
        }
    }
    *out_csv = csv;
    return HALA_OK;

cleanup:
    hala_free(csv);
    return status;
}

static void hala_fem__public_workflow_run_dispose(hala_fem_public_workflow_run_t* run)
{
    if (run == NULL) {
        return;
    }
    hala_free(run->request_id);
    run->request_id = NULL;
    hala_fem__free_owned_string_list(run->written_assets, run->written_asset_count);
    run->written_assets = NULL;
    run->written_asset_count = 0u;
    hala_free(run->materialized_root);
    run->materialized_root = NULL;
    hala_free(run->diagnostic_tags_csv);
    run->diagnostic_tags_csv = NULL;
    run->workflow_entry = NULL;
    run->regression_sample = NULL;
    run->result_object_pack = NULL;
    run->cache_pack = NULL;
    run->acceptance_evaluation = NULL;
    run->workspace_entry = NULL;
    run->bridge_free = false;
    run->ready_for_first_usable = false;
}

const hala_fem_foundation_packet_t* hala_fem_foundation_packet_get(void)
{
    return &g_hala_fem_foundation_packet;
}

const hala_fem_foundation_freeze_snapshot_t* hala_fem_foundation_freeze_snapshot_get(void)
{
    return &g_hala_fem_foundation_freeze_snapshot;
}

size_t hala_fem_asset_path_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_asset_paths);
}

const char* hala_fem_asset_path_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_asset_paths, HALA_FEM_ARRAY_COUNT(g_hala_fem_asset_paths), index);
}

static const hala_fem_capability_contract_t* hala_fem__capability_contract_from_group(
    const char* const* capability_ids,
    size_t capability_count,
    size_t index,
    hala_fem_commitment_t expected_commitment)
{
    const char* capability_id = hala_fem__string_at(capability_ids, capability_count, index);
    const hala_fem_capability_contract_t* contract = NULL;

    if (capability_id == NULL) {
        return NULL;
    }
    contract = hala_fem_capability_contract_find(capability_id);
    if (contract == NULL || contract->commitment != expected_commitment) {
        return NULL;
    }
    return contract;
}

size_t hala_fem_public_capability_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities);
}

const char* hala_fem_public_capability_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_public_capabilities, HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities), index);
}

const hala_fem_capability_contract_t* hala_fem_public_capability_contract_at(size_t index)
{
    return hala_fem__capability_contract_from_group(
        g_hala_fem_public_capabilities,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_public_capabilities),
        index,
        HALA_FEM_COMMITMENT_PUBLIC_MAINLINE
    );
}

size_t hala_fem_internal_validation_capability_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities);
}

const char* hala_fem_internal_validation_capability_at(size_t index)
{
    return hala_fem__string_at(
        g_hala_fem_internal_validation_capabilities,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities),
        index
    );
}

const hala_fem_capability_contract_t* hala_fem_internal_validation_capability_contract_at(
    size_t index)
{
    return hala_fem__capability_contract_from_group(
        g_hala_fem_internal_validation_capabilities,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_internal_validation_capabilities),
        index,
        HALA_FEM_COMMITMENT_INTERNAL_VALIDATION
    );
}

size_t hala_fem_capability_contract_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts);
}

const hala_fem_capability_contract_t* hala_fem_capability_contract_at(size_t index)
{
    return (const hala_fem_capability_contract_t*)hala_fem__struct_at(
        g_hala_fem_capability_contracts,
        sizeof(g_hala_fem_capability_contracts[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts),
        index
    );
}

const hala_fem_capability_contract_t* hala_fem_capability_contract_find(const char* capability_id)
{
    size_t index;
    if (capability_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_contracts); ++index) {
        if (strcmp(g_hala_fem_capability_contracts[index].capability_id, capability_id) == 0) {
            return &g_hala_fem_capability_contracts[index];
        }
    }
    return NULL;
}

size_t hala_fem_runtime_alignment_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_runtime_alignment);
}

const char* hala_fem_runtime_alignment_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_runtime_alignment, HALA_FEM_ARRAY_COUNT(g_hala_fem_runtime_alignment), index);
}

size_t hala_fem_shared_foundation_reuse_point_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_shared_foundation_reuse_points);
}

const hala_fem_shared_foundation_reuse_point_t* hala_fem_shared_foundation_reuse_point_at(
    size_t index)
{
    return (const hala_fem_shared_foundation_reuse_point_t*)hala_fem__struct_at(
        g_hala_fem_shared_foundation_reuse_points,
        sizeof(g_hala_fem_shared_foundation_reuse_points[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_shared_foundation_reuse_points),
        index
    );
}

const hala_fem_shared_foundation_reuse_point_t* hala_fem_shared_foundation_reuse_point_find(
    const char* reuse_id)
{
    size_t index;
    if (reuse_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_shared_foundation_reuse_points); ++index) {
        if (strcmp(g_hala_fem_shared_foundation_reuse_points[index].reuse_id, reuse_id) == 0) {
            return &g_hala_fem_shared_foundation_reuse_points[index];
        }
    }
    return NULL;
}

size_t hala_fem_integration_target_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_integration_targets);
}

const char* hala_fem_integration_target_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_integration_targets, HALA_FEM_ARRAY_COUNT(g_hala_fem_integration_targets), index);
}

size_t hala_fem_reference_profile_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_reference_profiles);
}

const char* hala_fem_reference_profile_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_reference_profiles, HALA_FEM_ARRAY_COUNT(g_hala_fem_reference_profiles), index);
}

size_t hala_fem_hardware_lane_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_hardware_lanes);
}

const char* hala_fem_hardware_lane_at(size_t index)
{
    return hala_fem__string_at(g_hala_fem_hardware_lanes, HALA_FEM_ARRAY_COUNT(g_hala_fem_hardware_lanes), index);
}

size_t hala_fem_formal_asset_descriptor_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors);
}

const hala_fem_formal_asset_descriptor_t* hala_fem_formal_asset_descriptor_at(size_t index)
{
    return (const hala_fem_formal_asset_descriptor_t*)hala_fem__struct_at(
        g_hala_fem_formal_asset_descriptors,
        sizeof(g_hala_fem_formal_asset_descriptors[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors),
        index
    );
}

const hala_fem_formal_asset_descriptor_t* hala_fem_formal_asset_descriptor_find(
    const char* asset_id_or_path)
{
    size_t index;
    if (asset_id_or_path == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors); ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = &g_hala_fem_formal_asset_descriptors[index];
        const char* relative_path = hala_fem__relative_file_asset_path(descriptor->file_asset);
        if (strcmp(descriptor->asset_id, asset_id_or_path) == 0) {
            return descriptor;
        }
        if (descriptor->file_asset != NULL && hala_fem__path_equals(descriptor->file_asset, asset_id_or_path)) {
            return descriptor;
        }
        if (relative_path != NULL && hala_fem__path_equals(relative_path, asset_id_or_path)) {
            return descriptor;
        }
        if (descriptor->logical_asset != NULL && strcmp(descriptor->logical_asset, asset_id_or_path) == 0) {
            return descriptor;
        }
    }
    return NULL;
}

size_t hala_fem_formal_asset_catalog_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_catalog);
}

const char* hala_fem_formal_asset_catalog_at(size_t index)
{
    return hala_fem__string_at(
        g_hala_fem_formal_asset_catalog,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_catalog),
        index
    );
}

size_t hala_fem_formal_file_asset_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets);
}

const hala_fem_formal_asset_descriptor_t* hala_fem_formal_file_asset_at(size_t index)
{
    return (const hala_fem_formal_asset_descriptor_t*)hala_fem__struct_ptr_at(
        (const void* const*)g_hala_fem_formal_file_assets,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets),
        index
    );
}

const hala_fem_formal_asset_descriptor_t* hala_fem_formal_file_asset_find(
    const char* asset_id_or_path)
{
    return hala_fem__formal_file_asset_lookup(asset_id_or_path);
}

const char* hala_fem_formal_file_asset_payload(const char* asset_id_or_path)
{
    const hala_fem_formal_asset_descriptor_t* descriptor =
        hala_fem__formal_file_asset_lookup(asset_id_or_path);
    return hala_fem__formal_file_asset_payload_from_descriptor(descriptor);
}

const char* hala_fem_foundation_json(void)
{
    return g_hala_fem_variational_foundation_freeze_json;
}

const char* hala_fem_task_sheet_jsonl(void)
{
    return g_hala_fem_variational_task_sheet_jsonl;
}

const char* hala_fem_workspace_entry_json(void)
{
    return g_hala_fem_variational_workspace_entry_json;
}

const char* hala_fem_diagnostic_contract_json(void)
{
    return g_hala_fem_variational_diagnostic_contract_json;
}

const char* hala_fem_performance_baseline_json(void)
{
    return g_hala_fem_variational_performance_baseline_json;
}

const char* hala_fem_public_workflow_guide_json(void)
{
    return g_hala_fem_variational_public_workflow_guide_json;
}

const char* hala_fem_reference_workflow_guide_json(void)
{
    return g_hala_fem_variational_reference_workflow_guide_json;
}

const char* hala_fem_hardware_promotion_plan_json(void)
{
    return g_hala_fem_variational_hardware_promotion_plan_json;
}

const char* hala_fem_external_bridge_exit_plan_json(void)
{
    return g_hala_fem_variational_external_bridge_exit_plan_json;
}

const char* hala_fem_first_usable_readiness_json(void)
{
    return g_hala_fem_variational_first_usable_readiness_json;
}

hala_status_t hala_fem_formal_file_asset_read(
    const char* asset_id_or_path,
    const char* root,
    char** out_data,
    size_t* out_len)
{
    const hala_fem_formal_asset_descriptor_t* descriptor = hala_fem__formal_file_asset_lookup(asset_id_or_path);
    const char* payload;
    char* resolved_path = NULL;
    hala_status_t status;
    if (descriptor == NULL || out_data == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    if (out_len != NULL) {
        *out_len = 0u;
    }
    status = hala_fem__resolve_existing_formal_file_asset_path(descriptor, root, &resolved_path);
    if (status == HALA_OK) {
        status = hala_fem__read_text_file(resolved_path, out_data, out_len);
        hala_free(resolved_path);
        return status;
    }
    payload = hala_fem__formal_file_asset_payload_from_descriptor(descriptor);
    if (payload == NULL) {
        return status;
    }
    status = hala_fem__duplicate_string(payload, out_data);
    if (status == HALA_OK && out_len != NULL) {
        *out_len = strlen(payload);
    }
    return status;
}

void hala_fem_formal_file_asset_free(char* data)
{
    hala_free(data);
}

static hala_status_t hala_fem__foundation_asset_status_from_descriptor(
    const hala_fem_formal_asset_descriptor_t* descriptor,
    const char* root,
    hala_fem_foundation_asset_status_t* out_status)
{
    hala_fem_foundation_asset_status_t next_status;
    hala_status_t status;
    hala_status_t canonical_status;
    char* canonical_path = NULL;
    if (descriptor == NULL || out_status == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    next_status.asset_path = descriptor->file_asset;
    next_status.resolved_path = NULL;
    next_status.exists = false;
    next_status.in_sync = false;

    status = hala_fem__resolve_output_formal_file_asset_path(
        descriptor,
        root,
        &next_status.resolved_path
    );
    if (status != HALA_OK) {
        return status;
    }

    next_status.exists = hala_fem__file_exists(next_status.resolved_path);
    if (next_status.exists) {
        canonical_status = hala_fem__canonicalize_existing_path(
            next_status.resolved_path,
            &canonical_path
        );
        if (canonical_status == HALA_OK && canonical_path != NULL) {
            hala_free(next_status.resolved_path);
            next_status.resolved_path = canonical_path;
        }
        next_status.in_sync = hala_fem_formal_file_asset_validate(descriptor->asset_id, root) == HALA_OK;
    }

    *out_status = next_status;
    return HALA_OK;
}

hala_status_t hala_fem_foundation_asset_status(
    const char* asset_id_or_path,
    const char* root,
    hala_fem_foundation_asset_status_t* out_status)
{
    const hala_fem_formal_asset_descriptor_t* descriptor =
        hala_fem__formal_file_asset_lookup(asset_id_or_path);
    return hala_fem__foundation_asset_status_from_descriptor(descriptor, root, out_status);
}

void hala_fem_foundation_asset_status_dispose(hala_fem_foundation_asset_status_t* status)
{
    if (status == NULL) {
        return;
    }
    hala_free(status->resolved_path);
    status->asset_path = NULL;
    status->resolved_path = NULL;
    status->exists = false;
    status->in_sync = false;
}

size_t hala_fem_foundation_asset_status_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets);
}

hala_status_t hala_fem_foundation_asset_status_at(
    size_t index,
    const char* root,
    hala_fem_foundation_asset_status_t* out_status)
{
    if (index >= HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets)) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_fem__foundation_asset_status_from_descriptor(
        g_hala_fem_formal_file_assets[index],
        root,
        out_status
    );
}

hala_status_t hala_fem_foundation_assets_in_sync(const char* root, bool* out_in_sync)
{
    size_t index;
    if (out_in_sync == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_in_sync = false;
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets); ++index) {
        hala_fem_foundation_asset_status_t status = {0};
        hala_status_t result = hala_fem_foundation_asset_status_at(index, root, &status);
        if (result != HALA_OK) {
            return result;
        }
        if (!status.exists || !status.in_sync) {
            hala_fem_foundation_asset_status_dispose(&status);
            return HALA_OK;
        }
        hala_fem_foundation_asset_status_dispose(&status);
    }
    *out_in_sync = true;
    return HALA_OK;
}

hala_status_t hala_fem_formal_file_asset_write(
    const char* asset_id_or_path,
    const char* root_directory)
{
    const hala_fem_formal_asset_descriptor_t* descriptor = hala_fem__formal_file_asset_lookup(asset_id_or_path);
    const char* payload;
    char* output_path = NULL;
    hala_status_t status;
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    payload = hala_fem__formal_file_asset_payload_from_descriptor(descriptor);
    if (payload == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    status = hala_fem__resolve_output_formal_file_asset_path(descriptor, root_directory, &output_path);
    if (status == HALA_OK) {
        status = hala_fem__write_text_file(output_path, payload, strlen(payload));
    }
    hala_free(output_path);
    return status;
}

hala_status_t hala_fem_write_foundation_assets(
    const char* root_directory,
    size_t* out_written_count)
{
    size_t index;
    size_t written_count = 0u;
    hala_status_t status = HALA_OK;
    if (out_written_count != NULL) {
        *out_written_count = 0u;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets); ++index) {
        status = hala_fem_formal_file_asset_write(
            g_hala_fem_formal_file_assets[index]->asset_id,
            root_directory
        );
        if (status != HALA_OK) {
            return status;
        }
        ++written_count;
    }
    if (out_written_count != NULL) {
        *out_written_count = written_count;
    }
    return HALA_OK;
}

hala_status_t hala_fem_formal_file_asset_validate(
    const char* asset_id_or_path,
    const char* root)
{
    const hala_fem_formal_asset_descriptor_t* descriptor = hala_fem__formal_file_asset_lookup(
        asset_id_or_path);
    const char* expected_payload = NULL;
    char* payload = NULL;
    size_t expected_len = 0u;
    size_t payload_len = 0u;
    hala_status_t status;
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem_formal_file_asset_read(asset_id_or_path, root, &payload, NULL);
    if (status != HALA_OK) {
        return status;
    }
    expected_payload = hala_fem__formal_file_asset_payload_from_descriptor(descriptor);
    if (expected_payload == NULL) {
        hala_fem_formal_file_asset_free(payload);
        return (hala_status_t)HALA_ERR_IO;
    }

    expected_len = strlen(expected_payload);
    payload_len = strlen(payload);
    if ((expected_len == payload_len && memcmp(expected_payload, payload, expected_len) == 0) ||
        hala_fem__json_text_equivalent(expected_payload, payload)) {
        hala_fem_formal_file_asset_free(payload);
        return HALA_OK;
    }

    hala_fem_formal_file_asset_free(payload);
    return (hala_status_t)HALA_ERR_FORMAT;
}

hala_status_t hala_fem_validate_formal_asset(
    const char* asset_id_or_path,
    const char* root)
{
    const hala_fem_formal_asset_descriptor_t* descriptor =
        hala_fem_formal_asset_descriptor_find(asset_id_or_path);
    const hala_fem_formal_asset_descriptor_t* backing_descriptor;
    if (descriptor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (descriptor->file_asset == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    backing_descriptor = hala_fem_formal_file_asset_find(descriptor->file_asset);
    if (backing_descriptor == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    return hala_fem_formal_file_asset_validate(backing_descriptor->asset_id, root);
}

hala_status_t hala_fem_load_foundation_manifest(
    const char* root,
    const hala_fem_foundation_packet_t** out_packet,
    const hala_fem_foundation_freeze_snapshot_t** out_snapshot)
{
    hala_status_t status;
    if (out_packet == NULL && out_snapshot == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    if (out_packet != NULL) {
        *out_packet = NULL;
    }
    if (out_snapshot != NULL) {
        *out_snapshot = NULL;
    }
    status = hala_fem_formal_file_asset_validate(HALA_FEM_FOUNDATION_MANIFEST_ASSET, root);
    if (status != HALA_OK) {
        return status;
    }
    if (out_packet != NULL) {
        *out_packet = &g_hala_fem_foundation_packet;
    }
    if (out_snapshot != NULL) {
        *out_snapshot = &g_hala_fem_foundation_freeze_snapshot;
    }
    return HALA_OK;
}

hala_status_t hala_fem_load_task_sheet(
    const char* root,
    const hala_fem_task_sheet_entry_t** out_entries,
    size_t* out_count)
{
    hala_status_t status;
    if (out_entries == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_entries = NULL;
    if (out_count != NULL) {
        *out_count = 0u;
    }
    status = hala_fem_formal_file_asset_validate(HALA_FEM_TASK_SHEET_ASSET, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_entries = g_hala_fem_task_sheet;
    if (out_count != NULL) {
        *out_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet);
    }
    return HALA_OK;
}

const hala_fem_workspace_entry_t* hala_fem_workspace_entry_find(const char* identifier)
{
    const hala_fem_workspace_entry_t* entry = &g_hala_fem_workspace_entry;
    if (identifier == NULL) {
        return NULL;
    }
    if (strcmp(identifier, "workspace_entry") == 0
        || strcmp(identifier, entry->entry_id) == 0
        || hala_fem__path_equals(identifier, entry->asset_path)
        || hala_fem__path_equals(identifier, HALA_FEM_WORKSPACE_ENTRY_ASSET)
        || hala_fem__path_equals(identifier, HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET)
        || strcmp(identifier, HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET) == 0) {
        return entry;
    }
    return NULL;
}

hala_status_t hala_fem_load_workspace_entry_for_deliverable(
    const char* deliverable_id,
    const char* root,
    const hala_fem_workspace_entry_t** out_entry)
{
    const hala_fem_formal_asset_descriptor_t* descriptor;
    hala_status_t status;
    if (deliverable_id == NULL || deliverable_id[0] == '\0' || out_entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_entry = NULL;
    descriptor = hala_fem_stage_deliverable_asset_descriptor_find(deliverable_id);
    if (descriptor == NULL || descriptor->kind == NULL
        || strcmp(descriptor->kind, "workspace_entry") != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem_formal_file_asset_validate(descriptor->asset_id, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_entry = hala_fem_workspace_entry_find(descriptor->asset_id);
    if (*out_entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

hala_status_t hala_fem_load_workspace_entry(
    const char* root,
    const hala_fem_workspace_entry_t** out_entry)
{
    return hala_fem_load_workspace_entry_for_deliverable(
        "foundation_workspace_entry",
        root,
        out_entry
    );
}

static hala_fem__foundation_stage_bundle_storage_t* hala_fem__foundation_stage_bundle_storage(void)
{
    static hala_fem__foundation_stage_bundle_storage_t s_storage;

    memset(&s_storage, 0, sizeof(s_storage));
    s_storage.bundle.bundle_id = HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID;
    s_storage.bundle.stage = HALA_FEM_STAGE_FOUNDATION_FREEZE;
    s_storage.bundle.foundation_packet = &g_hala_fem_foundation_packet;
    s_storage.bundle.stage_deliverables = g_hala_fem_stage_deliverables;
    s_storage.bundle.stage_deliverable_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables);
    s_storage.bundle.task_sheet = g_hala_fem_task_sheet;
    s_storage.bundle.task_sheet_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet);
    s_storage.bundle.regression_samples = g_hala_fem_regression_samples;
    s_storage.bundle.regression_sample_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples);
    s_storage.bundle.result_object_packs = g_hala_fem_result_object_packs;
    s_storage.bundle.result_object_pack_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_result_object_packs);
    s_storage.bundle.assembly_solve_cache_packs = g_hala_fem_assembly_solve_cache_packs;
    s_storage.bundle.assembly_solve_cache_pack_count =
        HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_solve_cache_packs);
    s_storage.bundle.acceptance_report = &g_hala_fem_acceptance_report;
    s_storage.bundle.workspace_entry = &g_hala_fem_workspace_entry;
    s_storage.bundle.first_usable_readiness_report = hala_fem_first_usable_readiness_report_get();
    s_storage.bundle.formal_file_assets = g_hala_fem_formal_file_assets;
    s_storage.bundle.formal_file_asset_count = HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_file_assets);
    return &s_storage;
}

static hala_status_t hala_fem__validate_foundation_stage_bundle_assets(
    const hala_fem_foundation_stage_bundle_t* bundle,
    const char* root)
{
    size_t index;
    if (bundle == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    for (index = 0u; index < bundle->formal_file_asset_count; ++index) {
        const hala_fem_formal_asset_descriptor_t* descriptor = bundle->formal_file_assets[index];
        hala_status_t status;
        if (descriptor == NULL || descriptor->asset_id == NULL) {
            return HALA_ERR_INVALID_ARG;
        }
        status = hala_fem_formal_file_asset_validate(descriptor->asset_id, root);
        if (status != HALA_OK) {
            return status;
        }
    }
    return HALA_OK;
}

size_t hala_fem_foundation_stage_bundle_count(void)
{
    return 1u;
}

const hala_fem_foundation_stage_bundle_t* hala_fem_foundation_stage_bundle_at(size_t index)
{
    if (index != 0u) {
        return NULL;
    }
    return &hala_fem__foundation_stage_bundle_storage()->bundle;
}

const hala_fem_foundation_stage_bundle_t* hala_fem_foundation_stage_bundle_find(
    const char* identifier)
{
    const hala_fem_foundation_stage_bundle_t* bundle;
    const hala_fem_first_usable_readiness_report_t* readiness;
    if (identifier == NULL || identifier[0] == '\0') {
        return NULL;
    }
    bundle = hala_fem_foundation_stage_bundle_at(0u);
    if (bundle == NULL || bundle->foundation_packet == NULL || bundle->workspace_entry == NULL) {
        return NULL;
    }
    readiness = bundle->first_usable_readiness_report;
    if (strcmp(identifier, bundle->bundle_id) == 0
        || hala_fem__stage_matches_identifier(bundle->stage, identifier)
        || strcmp(identifier, bundle->foundation_packet->packet_id) == 0
        || strcmp(identifier, bundle->acceptance_report->report_id) == 0
        || hala_fem__path_equals(identifier, bundle->acceptance_report->asset_path)
        || strcmp(identifier, bundle->workspace_entry->entry_id) == 0
        || hala_fem__path_equals(identifier, bundle->workspace_entry->asset_path)
        || hala_fem__path_equals(identifier, HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET)
        || hala_fem__path_equals(identifier, HALA_FEM_WORKSPACE_ENTRY_ASSET)
        || hala_fem__path_equals(identifier, HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET)
        || (readiness != NULL && strcmp(identifier, readiness->report_id) == 0)
        || hala_fem__path_equals(identifier, HALA_FEM_FIRST_USABLE_READINESS_ASSET)
        || hala_fem__path_equals(identifier, HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET)
        || hala_fem__path_equals(identifier, hala_fem__path_basename(bundle->workspace_entry->asset_path))
        || hala_fem__path_equals(identifier, hala_fem__path_basename(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET))
        || hala_fem__path_equals(identifier, hala_fem__path_basename(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET))) {
        return bundle;
    }
    return NULL;
}

hala_status_t hala_fem_load_foundation_stage_bundle(
    const char* identifier,
    const char* root,
    const hala_fem_foundation_stage_bundle_t** out_bundle)
{
    const hala_fem_foundation_stage_bundle_t* bundle =
        hala_fem_foundation_stage_bundle_find(identifier);
    hala_status_t status;
    if (out_bundle == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_bundle = NULL;
    if (bundle == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_foundation_stage_bundle_assets(bundle, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_bundle = bundle;
    return HALA_OK;
}

size_t hala_fem_formal_object_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_objects);
}

const hala_fem_formal_object_t* hala_fem_formal_object_at(size_t index)
{
    return (const hala_fem_formal_object_t*)hala_fem__struct_at(
        g_hala_fem_formal_objects,
        sizeof(g_hala_fem_formal_objects[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_objects),
        index
    );
}

const hala_fem_formal_object_t* hala_fem_formal_object_find(const char* object_id)
{
    size_t index;
    if (object_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_objects); ++index) {
        if (strcmp(g_hala_fem_formal_objects[index].object_id, object_id) == 0) {
            return &g_hala_fem_formal_objects[index];
        }
    }
    return NULL;
}

size_t hala_fem_formal_asset_pack_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_packs);
}

const hala_fem_formal_asset_pack_t* hala_fem_formal_asset_pack_at(size_t index)
{
    return (const hala_fem_formal_asset_pack_t*)hala_fem__struct_at(
        g_hala_fem_formal_asset_packs,
        sizeof(g_hala_fem_formal_asset_packs[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_packs),
        index
    );
}

const hala_fem_formal_asset_pack_t* hala_fem_formal_asset_pack_find(const char* pack_id)
{
    size_t index;
    if (pack_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_packs); ++index) {
        if (strcmp(g_hala_fem_formal_asset_packs[index].pack_id, pack_id) == 0) {
            return &g_hala_fem_formal_asset_packs[index];
        }
    }
    return NULL;
}

size_t hala_fem_formal_asset_pack_member_count(const char* pack_id)
{
    size_t count = 0u;
    (void)hala_fem__formal_asset_pack_members_for(pack_id, &count);
    return count;
}

const char* hala_fem_formal_asset_pack_member_at(const char* pack_id, size_t index)
{
    const char* const* members;
    size_t count = 0u;
    members = hala_fem__formal_asset_pack_members_for(pack_id, &count);
    if (members == NULL || index >= count) {
        return NULL;
    }
    return members[index];
}

size_t hala_fem_workflow_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_workflows);
}

const hala_fem_workflow_contract_t* hala_fem_workflow_at(size_t index)
{
    return (const hala_fem_workflow_contract_t*)hala_fem__struct_at(
        g_hala_fem_workflows,
        sizeof(g_hala_fem_workflows[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_workflows),
        index
    );
}

const hala_fem_workflow_contract_t* hala_fem_workflow_find(const char* workflow_id)
{
    size_t index;
    if (workflow_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_workflows); ++index) {
        if (strcmp(g_hala_fem_workflows[index].workflow_id, workflow_id) == 0) {
            return &g_hala_fem_workflows[index];
        }
    }
    return NULL;
}

size_t hala_fem_acceptance_gate_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gates);
}

const hala_fem_acceptance_gate_t* hala_fem_acceptance_gate_at(size_t index)
{
    return (const hala_fem_acceptance_gate_t*)hala_fem__struct_at(
        g_hala_fem_acceptance_gates,
        sizeof(g_hala_fem_acceptance_gates[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gates),
        index
    );
}

const hala_fem_acceptance_gate_t* hala_fem_acceptance_gate_find(const char* gate_id)
{
    size_t index;
    if (gate_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gates); ++index) {
        if (strcmp(g_hala_fem_acceptance_gates[index].gate_id, gate_id) == 0) {
            return &g_hala_fem_acceptance_gates[index];
        }
    }
    return NULL;
}

double hala_fem_acceptance_gate_observed_value(const char* gate_id)
{
    const hala_fem_acceptance_gate_t* gate = hala_fem_acceptance_gate_find(gate_id);
    double value = 0.0;
    if (gate == NULL) {
        return 0.0;
    }
    if (!hala_fem__acceptance_metric_value(gate->metric_id, &value)) {
        return 0.0;
    }
    return value;
}

bool hala_fem_acceptance_gate_passes(const char* gate_id)
{
    const hala_fem_acceptance_gate_t* gate = hala_fem_acceptance_gate_find(gate_id);
    double observed;
    if (gate == NULL) {
        return false;
    }
    if (!hala_fem__acceptance_metric_value(gate->metric_id, &observed)) {
        return false;
    }
    return hala_fem__comparator_passes(gate->comparator, observed, gate->threshold);
}

bool hala_fem_foundation_freeze_ready(void)
{
    return g_hala_fem_acceptance_report.accepted;
}

size_t hala_fem_task_sheet_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet);
}

const hala_fem_task_sheet_entry_t* hala_fem_task_sheet_at(size_t index)
{
    return (const hala_fem_task_sheet_entry_t*)hala_fem__struct_at(
        g_hala_fem_task_sheet,
        sizeof(g_hala_fem_task_sheet[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_task_sheet),
        index
    );
}

const hala_fem_task_sheet_entry_t* hala_fem_task_sheet_find(const char* task_id)
{
    size_t index = hala_fem__find_task_index(task_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_task_sheet[index];
}

size_t hala_fem_acceptance_case_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_cases);
}

const hala_fem_acceptance_case_t* hala_fem_acceptance_case_at(size_t index)
{
    return (const hala_fem_acceptance_case_t*)hala_fem__struct_at(
        g_hala_fem_acceptance_cases,
        sizeof(g_hala_fem_acceptance_cases[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_cases),
        index
    );
}

const hala_fem_acceptance_case_t* hala_fem_acceptance_case_find(const char* case_id)
{
    size_t index = hala_fem__find_acceptance_case_index(case_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_acceptance_cases[index];
}

const hala_fem_acceptance_report_t* hala_fem_acceptance_report_get(void)
{
    return &g_hala_fem_acceptance_report;
}

const hala_fem_first_usable_readiness_report_t* hala_fem_first_usable_readiness_report_get(void)
{
    hala_fem__first_usable_readiness_storage_t* storage =
        hala_fem__first_usable_readiness_storage();
    static bool s_initialized = false;

    if (!s_initialized) {
        hala_fem__fill_first_usable_readiness_report(storage);
        s_initialized = true;
    }
    return &storage->report;
}

const hala_fem_first_usable_readiness_report_t* hala_fem_first_usable_readiness_report_find(
    const char* identifier)
{
    const hala_fem_first_usable_readiness_report_t* report =
        hala_fem_first_usable_readiness_report_get();
    if (identifier == NULL || report == NULL) {
        return NULL;
    }
    if (strcmp(identifier, report->report_id) == 0
        || strcmp(identifier, "first_usable_readiness_report") == 0
        || hala_fem__stage_matches_identifier(report->target_stage, identifier)
        || hala_fem__path_equals(identifier, HALA_FEM_FIRST_USABLE_READINESS_ASSET)
        || hala_fem__path_equals(identifier, HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET)) {
        return report;
    }
    return NULL;
}

hala_status_t hala_fem_load_first_usable_readiness_report(
    const char* identifier,
    const char* root,
    const hala_fem_first_usable_readiness_report_t** out_report)
{
    const hala_fem_first_usable_readiness_report_t* report;
    hala_status_t status;
    if (out_report == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_report = NULL;
    report = hala_fem_first_usable_readiness_report_find(identifier);
    if (report == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem_validate_formal_asset("first_usable_readiness_report", root);
    if (status != HALA_OK) {
        return status;
    }
    *out_report = report;
    return HALA_OK;
}

size_t hala_fem_capability_promotion_status_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules);
}

const hala_fem_capability_promotion_status_t* hala_fem_capability_promotion_status_at(size_t index)
{
    hala_fem__ensure_capability_promotion_statuses_initialized();
    if (index >= HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules)) {
        return NULL;
    }
    return &hala_fem__capability_promotion_status_storage()[index].status;
}

const hala_fem_capability_promotion_status_t* hala_fem_capability_promotion_status_find(
    const char* capability_id)
{
    size_t index;
    hala_fem__ensure_capability_promotion_statuses_initialized();
    if (capability_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules); ++index) {
        const hala_fem_capability_promotion_status_t* status =
            &hala_fem__capability_promotion_status_storage()[index].status;
        if (status->capability_contract != NULL
            && strcmp(status->capability_contract->capability_id, capability_id) == 0) {
            return status;
        }
        if (status->promotion_rule != NULL
            && strcmp(status->promotion_rule->capability_id, capability_id) == 0) {
            return status;
        }
    }
    return NULL;
}

size_t hala_fem_acceptance_gate_evaluation_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gate_evaluations);
}

const hala_fem_gate_evaluation_t* hala_fem_acceptance_gate_evaluation_at(size_t index)
{
    return (const hala_fem_gate_evaluation_t*)hala_fem__struct_at(
        g_hala_fem_acceptance_gate_evaluations,
        sizeof(g_hala_fem_acceptance_gate_evaluations[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_gate_evaluations),
        index
    );
}

const hala_fem_gate_evaluation_t* hala_fem_acceptance_gate_evaluation_find(const char* gate_id)
{
    size_t index = hala_fem__find_acceptance_gate_evaluation_index(gate_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_acceptance_gate_evaluations[index];
}

size_t hala_fem_template_asset_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_template_assets);
}

const hala_fem_template_asset_t* hala_fem_template_asset_at(size_t index)
{
    return (const hala_fem_template_asset_t*)hala_fem__struct_at(
        g_hala_fem_template_assets,
        sizeof(g_hala_fem_template_assets[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_template_assets),
        index
    );
}

const hala_fem_template_asset_t* hala_fem_template_asset_find(const char* template_id)
{
    size_t index;
    if (template_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_template_assets); ++index) {
        if (strcmp(g_hala_fem_template_assets[index].template_id, template_id) == 0) {
            return &g_hala_fem_template_assets[index];
        }
    }
    return NULL;
}

size_t hala_fem_stage_deliverable_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables);
}

const hala_fem_stage_deliverable_t* hala_fem_stage_deliverable_at(size_t index)
{
    return (const hala_fem_stage_deliverable_t*)hala_fem__struct_at(
        g_hala_fem_stage_deliverables,
        sizeof(g_hala_fem_stage_deliverables[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables),
        index
    );
}

const hala_fem_stage_deliverable_t* hala_fem_stage_deliverable_find(const char* deliverable_id)
{
    size_t index;
    if (deliverable_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_stage_deliverables); ++index) {
        if (strcmp(g_hala_fem_stage_deliverables[index].deliverable_id, deliverable_id) == 0) {
            return &g_hala_fem_stage_deliverables[index];
        }
    }
    return NULL;
}

const hala_fem_formal_asset_descriptor_t* hala_fem_stage_deliverable_asset_descriptor_find(
    const char* deliverable_id)
{
    const hala_fem_formal_asset_descriptor_t* descriptor;
    size_t index;
    const hala_fem_stage_deliverable_t* deliverable =
        hala_fem_stage_deliverable_find(deliverable_id);
    if (deliverable == NULL || deliverable->asset_path == NULL) {
        return NULL;
    }
    descriptor = hala_fem_formal_file_asset_find(deliverable->asset_path);
    if (descriptor != NULL) {
        return descriptor;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_formal_asset_descriptors); ++index) {
        descriptor = &g_hala_fem_formal_asset_descriptors[index];
        if (descriptor->asset_id != NULL
            && hala_fem__path_equals(descriptor->asset_id, deliverable->asset_path)) {
            return descriptor;
        }
    }
    return hala_fem_formal_asset_descriptor_find(deliverable->asset_path);
}

size_t hala_fem_external_bridge_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_external_bridges);
}

const hala_fem_external_bridge_t* hala_fem_external_bridge_at(size_t index)
{
    return (const hala_fem_external_bridge_t*)hala_fem__struct_at(
        g_hala_fem_external_bridges,
        sizeof(g_hala_fem_external_bridges[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_external_bridges),
        index
    );
}

const hala_fem_external_bridge_t* hala_fem_external_bridge_find(const char* bridge_id)
{
    size_t index;
    if (bridge_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_external_bridges); ++index) {
        if (strcmp(g_hala_fem_external_bridges[index].bridge_id, bridge_id) == 0) {
            return &g_hala_fem_external_bridges[index];
        }
    }
    return NULL;
}

size_t hala_fem_capability_promotion_rule_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules);
}

const hala_fem_capability_promotion_rule_t* hala_fem_capability_promotion_rule_at(size_t index)
{
    return (const hala_fem_capability_promotion_rule_t*)hala_fem__struct_at(
        g_hala_fem_capability_promotion_rules,
        sizeof(g_hala_fem_capability_promotion_rules[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules),
        index
    );
}

const hala_fem_capability_promotion_rule_t* hala_fem_capability_promotion_rule_find(
    const char* capability_id)
{
    size_t index;
    if (capability_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_capability_promotion_rules); ++index) {
        if (strcmp(g_hala_fem_capability_promotion_rules[index].capability_id, capability_id) == 0) {
            return &g_hala_fem_capability_promotion_rules[index];
        }
    }
    return NULL;
}

size_t hala_fem_weak_form_object_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_weak_form_objects);
}

const hala_fem_weak_form_object_t* hala_fem_weak_form_object_at(size_t index)
{
    return (const hala_fem_weak_form_object_t*)hala_fem__struct_ptr_at(
        (const void* const*)g_hala_fem_weak_form_objects,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_weak_form_objects),
        index
    );
}

const hala_fem_weak_form_object_t* hala_fem_weak_form_object_find(const char* object_id)
{
    size_t index;
    const hala_fem_result_object_pack_t* pack;
    if (object_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_weak_form_objects); ++index) {
        if (strcmp(g_hala_fem_weak_form_objects[index]->object_id, object_id) == 0) {
            return g_hala_fem_weak_form_objects[index];
        }
    }
    pack = hala_fem__resolve_result_object_pack(object_id);
    if (pack != NULL) {
        return pack->weak_form_object;
    }
    return NULL;
}

hala_status_t hala_fem_load_weak_form_object(
    const char* identifier,
    const char* root,
    const hala_fem_weak_form_object_t** out_object)
{
    const hala_fem_weak_form_object_t* object;
    hala_status_t status;
    if (out_object == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_object = NULL;
    object = hala_fem_weak_form_object_find(identifier);
    if (object == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(object->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_object = object;
    return HALA_OK;
}

size_t hala_fem_variational_formulation_archive_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_variational_archives);
}

const hala_fem_variational_formulation_archive_t* hala_fem_variational_formulation_archive_at(
    size_t index)
{
    return (const hala_fem_variational_formulation_archive_t*)hala_fem__struct_ptr_at(
        (const void* const*)g_hala_fem_variational_archives,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_variational_archives),
        index
    );
}

const hala_fem_variational_formulation_archive_t* hala_fem_variational_formulation_archive_find(
    const char* archive_id)
{
    size_t index;
    const hala_fem_result_object_pack_t* pack;
    if (archive_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_variational_archives); ++index) {
        if (strcmp(g_hala_fem_variational_archives[index]->archive_id, archive_id) == 0) {
            return g_hala_fem_variational_archives[index];
        }
    }
    pack = hala_fem__resolve_result_object_pack(archive_id);
    if (pack != NULL) {
        return pack->formulation_archive;
    }
    return NULL;
}

hala_status_t hala_fem_load_variational_formulation_archive(
    const char* identifier,
    const char* root,
    const hala_fem_variational_formulation_archive_t** out_archive)
{
    const hala_fem_variational_formulation_archive_t* archive;
    hala_status_t status;
    if (out_archive == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_archive = NULL;
    archive = hala_fem_variational_formulation_archive_find(identifier);
    if (archive == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(archive->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_archive = archive;
    return HALA_OK;
}

size_t hala_fem_constraint_record_count(void)
{
    return hala_fem__total_constraint_record_count();
}

const hala_fem_constraint_record_t* hala_fem_constraint_record_at(size_t index)
{
    size_t sample_index;
    size_t remaining = index;
    for (sample_index = 0u; sample_index < HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples); ++sample_index) {
        const hala_fem_regression_sample_t* sample = &g_hala_fem_regression_samples[sample_index];
        if (remaining < sample->constraint_record_count) {
            return sample->constraint_records + remaining;
        }
        remaining -= sample->constraint_record_count;
    }
    return NULL;
}

const hala_fem_constraint_record_t* hala_fem_constraint_record_find(const char* record_id)
{
    size_t index;
    if (record_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < hala_fem_constraint_record_count(); ++index) {
        const hala_fem_constraint_record_t* record = hala_fem_constraint_record_at(index);
        if (record != NULL && strcmp(record->record_id, record_id) == 0) {
            return record;
        }
    }
    return NULL;
}

hala_status_t hala_fem_load_constraint_records_for_sample(
    const char* identifier,
    const char* root,
    const hala_fem_constraint_record_t** out_records,
    size_t* out_count)
{
    const hala_fem_result_object_pack_t* pack;
    hala_status_t status;
    if (out_records == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_records = NULL;
    if (out_count != NULL) {
        *out_count = 0u;
    }
    pack = hala_fem__resolve_result_object_pack(identifier);
    if (pack == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(pack->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_records = pack->constraint_records;
    if (out_count != NULL) {
        *out_count = pack->constraint_record_count;
    }
    return HALA_OK;
}

hala_status_t hala_fem_load_constraint_record(
    const char* record_id,
    const char* root,
    const hala_fem_constraint_record_t** out_record)
{
    const hala_fem_constraint_record_t* record;
    hala_status_t status;
    if (out_record == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_record = NULL;
    record = hala_fem_constraint_record_find(record_id);
    if (record == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(record->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_record = record;
    return HALA_OK;
}

size_t hala_fem_interpretation_report_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_interpretation_reports);
}

const hala_fem_interpretation_report_t* hala_fem_interpretation_report_at(size_t index)
{
    return (const hala_fem_interpretation_report_t*)hala_fem__struct_ptr_at(
        (const void* const*)g_hala_fem_interpretation_reports,
        HALA_FEM_ARRAY_COUNT(g_hala_fem_interpretation_reports),
        index
    );
}

const hala_fem_interpretation_report_t* hala_fem_interpretation_report_find(const char* report_id)
{
    size_t index;
    const hala_fem_result_object_pack_t* pack;
    if (report_id == NULL) {
        return NULL;
    }
    for (index = 0u; index < HALA_FEM_ARRAY_COUNT(g_hala_fem_interpretation_reports); ++index) {
        if (strcmp(g_hala_fem_interpretation_reports[index]->report_id, report_id) == 0) {
            return g_hala_fem_interpretation_reports[index];
        }
    }
    pack = hala_fem__resolve_result_object_pack(report_id);
    if (pack != NULL) {
        return pack->interpretation_report;
    }
    return NULL;
}

hala_status_t hala_fem_load_interpretation_report(
    const char* identifier,
    const char* root,
    const hala_fem_interpretation_report_t** out_report)
{
    const hala_fem_interpretation_report_t* report;
    hala_status_t status;
    if (out_report == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_report = NULL;
    report = hala_fem_interpretation_report_find(identifier);
    if (report == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(report->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_report = report;
    return HALA_OK;
}

size_t hala_fem_regression_sample_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples);
}

const hala_fem_regression_sample_t* hala_fem_regression_sample_at(size_t index)
{
    return (const hala_fem_regression_sample_t*)hala_fem__struct_at(
        g_hala_fem_regression_samples,
        sizeof(g_hala_fem_regression_samples[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_regression_samples),
        index
    );
}

const hala_fem_regression_sample_t* hala_fem_regression_sample_find(
    const char* sample_identifier)
{
    size_t index = hala_fem__find_sample_index(sample_identifier);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_regression_samples[index];
}

hala_status_t hala_fem_load_regression_sample_pack(
    const char* identifier,
    const char* root,
    const hala_fem_regression_sample_t** out_sample)
{
    const hala_fem_regression_sample_t* sample;
    hala_status_t status;
    if (out_sample == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_sample = NULL;
    sample = hala_fem__resolve_regression_sample(identifier);
    if (sample == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(sample->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_sample = sample;
    return HALA_OK;
}

size_t hala_fem_constraint_record_count_for_sample(size_t sample_index)
{
    const hala_fem_regression_sample_t* sample = hala_fem_regression_sample_at(sample_index);
    if (sample == NULL) {
        return 0u;
    }
    return sample->constraint_record_count;
}

const hala_fem_constraint_record_t* hala_fem_constraint_record_for_sample_at(
    size_t sample_index,
    size_t constraint_index)
{
    const hala_fem_regression_sample_t* sample = hala_fem_regression_sample_at(sample_index);
    if (sample == NULL || constraint_index >= sample->constraint_record_count) {
        return NULL;
    }
    return sample->constraint_records + constraint_index;
}

size_t hala_fem_result_object_pack_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_result_object_packs);
}

const hala_fem_result_object_pack_t* hala_fem_result_object_pack_at(size_t index)
{
    return (const hala_fem_result_object_pack_t*)hala_fem__struct_at(
        g_hala_fem_result_object_packs,
        sizeof(g_hala_fem_result_object_packs[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_result_object_packs),
        index
    );
}

const hala_fem_result_object_pack_t* hala_fem_result_object_pack_find(const char* sample_or_pack_id)
{
    size_t index = hala_fem__find_result_object_pack_index(sample_or_pack_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_result_object_packs[index];
}

hala_status_t hala_fem_load_result_object_pack(
    const char* identifier,
    const char* root,
    const hala_fem_result_object_pack_t** out_pack)
{
    const hala_fem_result_object_pack_t* pack;
    hala_status_t status;
    if (out_pack == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_pack = NULL;
    pack = hala_fem__resolve_result_object_pack(identifier);
    if (pack == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(pack->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_pack = pack;
    return HALA_OK;
}

size_t hala_fem_assembly_solve_cache_pack_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_solve_cache_packs);
}

const hala_fem_assembly_solve_cache_pack_t* hala_fem_assembly_solve_cache_pack_at(size_t index)
{
    return (const hala_fem_assembly_solve_cache_pack_t*)hala_fem__struct_at(
        g_hala_fem_assembly_solve_cache_packs,
        sizeof(g_hala_fem_assembly_solve_cache_packs[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_assembly_solve_cache_packs),
        index
    );
}

const hala_fem_assembly_solve_cache_pack_t* hala_fem_assembly_solve_cache_pack_find(
    const char* sample_or_pack_id)
{
    size_t index = hala_fem__find_assembly_solve_cache_pack_index(sample_or_pack_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_assembly_solve_cache_packs[index];
}

hala_status_t hala_fem_load_assembly_solve_cache_pack(
    const char* identifier,
    const char* root,
    const hala_fem_assembly_solve_cache_pack_t** out_pack)
{
    const hala_fem_assembly_solve_cache_pack_t* pack;
    hala_status_t status;
    if (out_pack == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_pack = NULL;
    pack = hala_fem__resolve_assembly_solve_cache_pack(identifier);
    if (pack == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_loaded_formal_asset(pack->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_pack = pack;
    return HALA_OK;
}

size_t hala_fem_acceptance_evaluation_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_evaluations);
}

const hala_fem_acceptance_evaluation_t* hala_fem_acceptance_evaluation_at(size_t index)
{
    return (const hala_fem_acceptance_evaluation_t*)hala_fem__struct_at(
        g_hala_fem_acceptance_evaluations,
        sizeof(g_hala_fem_acceptance_evaluations[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_acceptance_evaluations),
        index
    );
}

const hala_fem_acceptance_evaluation_t* hala_fem_acceptance_evaluation_find(const char* case_id)
{
    size_t index = hala_fem__find_acceptance_evaluation_index(case_id);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_acceptance_evaluations[index];
}

size_t hala_fem_public_workflow_entry_count(void)
{
    return HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries);
}

const hala_fem_public_workflow_entry_t* hala_fem_public_workflow_entry_at(size_t index)
{
    return (const hala_fem_public_workflow_entry_t*)hala_fem__struct_at(
        g_hala_fem_public_workflow_entries,
        sizeof(g_hala_fem_public_workflow_entries[0]),
        HALA_FEM_ARRAY_COUNT(g_hala_fem_public_workflow_entries),
        index
    );
}

const hala_fem_public_workflow_entry_t* hala_fem_public_workflow_entry_find(
    const char* identifier)
{
    size_t index = hala_fem__find_public_workflow_entry_index(identifier);
    if (index == (size_t)-1) {
        return NULL;
    }
    return &g_hala_fem_public_workflow_entries[index];
}

static hala_status_t hala_fem__validate_public_workflow_entry_assets(
    const hala_fem_public_workflow_entry_t* entry,
    const char* root)
{
    const hala_fem_task_sheet_entry_t* task_sheet = NULL;
    const hala_fem_workspace_entry_t* workspace_entry = NULL;
    size_t task_count = 0u;
    hala_status_t status;

    if (entry == NULL
        || entry->task_sheet_entry == NULL
        || entry->acceptance_case == NULL
        || entry->acceptance_evaluation == NULL
        || entry->regression_sample == NULL
        || entry->result_object_pack == NULL
        || entry->cache_pack == NULL
        || entry->workspace_entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_fem_load_task_sheet(root, &task_sheet, &task_count);
    if (status != HALA_OK) {
        return status;
    }
    if (task_sheet == NULL
        || task_count == 0u
        || hala_fem_task_sheet_find(entry->task_sheet_entry->task_id) != entry->task_sheet_entry) {
        return HALA_ERR_INVALID_ARG;
    }

    status = hala_fem_validate_formal_asset(
        "multiphysics_regression_sample_pack/acceptance_report",
        root
    );
    if (status != HALA_OK) {
        return status;
    }
    status = hala_fem__validate_loaded_formal_asset(entry->regression_sample->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_fem__validate_loaded_formal_asset(entry->result_object_pack->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_fem__validate_loaded_formal_asset(entry->cache_pack->asset_path, root);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_fem_load_workspace_entry(root, &workspace_entry);
    if (status != HALA_OK) {
        return status;
    }
    if (workspace_entry != entry->workspace_entry) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

hala_status_t hala_fem_load_public_workflow_entry(
    const char* identifier,
    const char* root,
    const hala_fem_public_workflow_entry_t** out_entry)
{
    const hala_fem_public_workflow_entry_t* entry;
    hala_status_t status;
    if (out_entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_entry = NULL;
    entry = hala_fem_public_workflow_entry_find(identifier);
    if (entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fem__validate_public_workflow_entry_assets(entry, root);
    if (status != HALA_OK) {
        return status;
    }
    *out_entry = entry;
    return HALA_OK;
}

bool hala_fem_public_workflow_ready_for_first_usable(const char* identifier)
{
    const hala_fem_public_workflow_entry_t* entry =
        hala_fem_public_workflow_entry_find(identifier);
    return entry != NULL && entry->ready_for_first_usable;
}

hala_status_t hala_fem_confirm_weak_boundaries(
    const char* identifier,
    hala_fem_weak_boundary_confirmation_t* out_confirmation)
{
    const hala_fem_result_object_pack_t* pack;
    const hala_fem_weak_form_object_t* weak_form;
    const hala_fem_constraint_record_t* records;
    size_t record_count;
    bool runtime_diagnostic_reuse;
    bool weak_boundary_diagnostic_reuse;

    if (out_confirmation == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(out_confirmation, 0, sizeof(*out_confirmation));
    pack = hala_fem__resolve_result_object_pack(identifier);
    if (pack == NULL || pack->weak_form_object == NULL || pack->constraint_records == NULL
        || pack->constraint_record_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    weak_form = pack->weak_form_object;
    records = pack->constraint_records;
    record_count = pack->constraint_record_count;

    runtime_diagnostic_reuse =
        hala_fem__csv_contains_literal(
            weak_form->diagnostic_tags_csv,
            "shared_runtime_error_model")
        && hala_fem__weak_form_terms_all_have_diagnostic_tag(
            weak_form,
            "shared_runtime_error_model")
        && hala_fem__constraint_records_all_have_diagnostic_tag(
            records,
            record_count,
            "shared_runtime_error_model");
    weak_boundary_diagnostic_reuse =
        hala_fem__weak_form_terms_any_have_diagnostic_tag(
            weak_form,
            "weak_boundary_confirmation")
        || hala_fem__constraint_records_any_have_diagnostic_tag(
            records,
            record_count,
            "weak_boundary_confirmation");

    out_confirmation->result_object_pack = pack;
    out_confirmation->weak_form_object = weak_form;
    out_confirmation->constraint_records = records;
    out_confirmation->constraint_record_count = record_count;
    out_confirmation->constraint_channels_declared =
        hala_fem__constraint_record_channels_declared(weak_form, records, record_count);
    out_confirmation->constraint_fields_resolve =
        hala_fem__constraint_record_fields_resolve(weak_form, records, record_count);
    out_confirmation->constraint_workflows_resolve =
        hala_fem__constraint_record_workflows_resolve(weak_form, records, record_count);
    out_confirmation->constraint_weak_form_ids_match =
        hala_fem__constraint_record_weak_form_ids_match(weak_form, records, record_count);
    out_confirmation->runtime_diagnostic_reuse = runtime_diagnostic_reuse;
    out_confirmation->weak_boundary_diagnostic_reuse = weak_boundary_diagnostic_reuse;
    out_confirmation->diagnostic_tags_csv = weak_form->diagnostic_tags_csv;
    out_confirmation->passed =
        out_confirmation->constraint_channels_declared
        && out_confirmation->constraint_fields_resolve
        && out_confirmation->constraint_workflows_resolve
        && out_confirmation->constraint_weak_form_ids_match
        && runtime_diagnostic_reuse
        && weak_boundary_diagnostic_reuse;
    return HALA_OK;
}

bool hala_fem_weak_boundaries_confirmed(const char* identifier)
{
    hala_fem_weak_boundary_confirmation_t confirmation;
    return hala_fem_confirm_weak_boundaries(identifier, &confirmation) == HALA_OK
        && confirmation.passed;
}

hala_status_t hala_fem_execute_public_workflow(
    const char* identifier,
    const char* root_directory,
    bool write_foundation_assets,
    hala_fem_public_workflow_run_t** out_run)
{
    const hala_fem_public_workflow_entry_t* entry;
    hala_fem_public_workflow_run_t* run;
    hala_status_t status;
    if (out_run == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    *out_run = NULL;
    entry = hala_fem_public_workflow_entry_find(identifier);
    if (entry == NULL
        || entry->task_sheet_entry == NULL
        || entry->regression_sample == NULL
        || entry->result_object_pack == NULL
        || entry->cache_pack == NULL
        || entry->acceptance_evaluation == NULL
        || entry->workspace_entry == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    run = (hala_fem_public_workflow_run_t*)hala_calloc(1u, sizeof(*run));
    if (run == NULL) {
        return HALA_ERR_ALLOC;
    }
    status = hala_fem__duplicate_prefixed_string(
        "public_workflow_run.",
        entry->task_sheet_entry->task_id,
        &run->request_id
    );
    if (status != HALA_OK) {
        hala_fem__public_workflow_run_dispose(run);
        hala_free(run);
        return status;
    }
    run->workflow_entry = entry;
    run->regression_sample = entry->regression_sample;
    run->result_object_pack = entry->result_object_pack;
    run->cache_pack = entry->cache_pack;
    run->acceptance_evaluation = entry->acceptance_evaluation;
    run->workspace_entry = entry->workspace_entry;
    run->bridge_free = entry->bridge_free;
    run->ready_for_first_usable = entry->ready_for_first_usable;
    if (write_foundation_assets) {
        char* output_root = NULL;
        status = hala_fem__collect_written_foundation_assets(
            root_directory,
            &run->written_assets,
            &run->written_asset_count
        );
        if (status != HALA_OK) {
            hala_fem__public_workflow_run_dispose(run);
            hala_free(run);
            return status;
        }
        status = hala_fem__resolve_output_asset_root(root_directory, &output_root);
        if (status != HALA_OK) {
            hala_fem__public_workflow_run_dispose(run);
            hala_free(run);
            return status;
        }
        status = hala_fem__canonicalize_existing_path(output_root, &run->materialized_root);
        hala_free(output_root);
        if (status != HALA_OK) {
            hala_fem__public_workflow_run_dispose(run);
            hala_free(run);
            return status;
        }
    }
    status = hala_fem__build_public_workflow_run_diagnostic_tags(
        entry,
        write_foundation_assets,
        &run->diagnostic_tags_csv
    );
    if (status != HALA_OK) {
        hala_fem__public_workflow_run_dispose(run);
        hala_free(run);
        return status;
    }
    *out_run = run;
    return HALA_OK;
}

void hala_fem_public_workflow_run_free(hala_fem_public_workflow_run_t* run)
{
    if (run == NULL) {
        return;
    }
    hala_fem__public_workflow_run_dispose(run);
    hala_free(run);
}

const hala_fem_workspace_entry_t* hala_fem_workspace_entry_get(void)
{
    return &g_hala_fem_workspace_entry;
}
