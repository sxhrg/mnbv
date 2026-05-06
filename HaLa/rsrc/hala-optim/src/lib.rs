//! HaLa Optimization — Unconstrained, constrained, global optimization, root finding

use std::borrow::Cow;
use std::collections::{BTreeMap, HashSet};
use std::f64;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const HALA_OPTIM_LP_FOUNDATION_PACKET_JSON: &str =
    include_str!("../assets/lp.freeze.v1/foundation_packet.json");
pub const HALA_OPTIM_LP_FORMAL_OBJECTS_JSON: &str =
    include_str!("../assets/lp.freeze.v1/formal_objects.json");
pub const HALA_OPTIM_LP_WORKFLOW_CONTRACTS_JSON: &str =
    include_str!("../assets/lp.freeze.v1/workflow_contracts.json");
pub const HALA_OPTIM_LP_ACCEPTANCE_GATES_JSON: &str =
    include_str!("../assets/lp.freeze.v1/acceptance_gates.json");
pub const HALA_OPTIM_LP_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../assets/lp.freeze.v1/acceptance_report.json");
pub const HALA_OPTIM_LP_TEMPLATE_ASSETS_JSON: &str =
    include_str!("../assets/lp.freeze.v1/template_assets.json");
pub const HALA_OPTIM_LP_TEMPLATE_BUNDLES_JSON: &str =
    include_str!("../assets/lp.freeze.v1/template_bundles.json");
pub const HALA_OPTIM_LP_STAGE_DELIVERABLES_JSON: &str =
    include_str!("../assets/lp.freeze.v1/stage_deliverables.json");
pub const HALA_OPTIM_LP_PROMOTION_RULES_JSON: &str =
    include_str!("../assets/lp.freeze.v1/promotion_rules.json");
pub const HALA_OPTIM_LP_CAPABILITY_CONTRACTS_JSON: &str =
    include_str!("../assets/lp.freeze.v1/capability_contracts.json");
pub const HALA_OPTIM_LP_EXTERNAL_BRIDGE_PLAN_JSON: &str =
    include_str!("../assets/lp.freeze.v1/external_bridge_plan.json");
pub const HALA_OPTIM_LP_FIRST_USABLE_READINESS_REPORT_JSON: &str =
    include_str!("../assets/lp.freeze.v1/first_usable_readiness_report.json");
pub const HALA_OPTIM_LP_WORKSPACE_ROUTES_JSON: &str =
    include_str!("../assets/lp.freeze.v1/workspace_routes.json");
pub const HALA_OPTIM_LP_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../assets/lp.freeze.v1/workspace_entry.json");
pub const HALA_OPTIM_LP_ASSET_CATALOG_JSON: &str =
    include_str!("../assets/lp.freeze.v1/asset_catalog.json");
pub const HALA_OPTIM_LP_FOUNDATION_BUNDLE_JSON: &str =
    include_str!("../assets/lp.freeze.v1/foundation_bundle.json");
pub const HALA_OPTIM_LP_FORMAL_MODEL_OBJECT_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/optimization_result_object_pack/lp_model_object/object.json"
);
pub const HALA_OPTIM_LP_FORMAL_ARCHIVE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/model_and_solve_log_cache_bundle/constraint_matrix_archive/archive.json"
);
pub const HALA_OPTIM_LP_FORMAL_BASIS_RECORD_JSON: &str =
    include_str!("../assets/lp.freeze.v1/optimization_result_object_pack/basis_record/record.json");
pub const HALA_OPTIM_LP_FORMAL_OPTIMALITY_REPORT_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/optimization_result_object_pack/optimality_report/report.json"
);
pub const HALA_OPTIM_LP_FORMAL_RESULT_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/optimization_result_object_pack/result_object_bundle/bundle.json"
);
pub const HALA_OPTIM_LP_FORMAL_SOLVE_LOG_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/model_and_solve_log_cache_bundle/solve_log_cache_bundle/bundle.json"
);
pub const HALA_OPTIM_LP_TEACHING_SAMPLE_JSON: &str =
    include_str!("../assets/lp.freeze.v1/lp_teaching_sample/sample.json");
pub const HALA_OPTIM_LP_DENSE_REGRESSION_SAMPLE_JSON: &str =
    include_str!("../assets/lp.freeze.v1/lp_dense_regression_sample/sample.json");
pub const HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_SAMPLE_JSON: &str =
    include_str!("../assets/lp.freeze.v1/lp_sparse_load_regression_sample/sample.json");
pub const HALA_OPTIM_LP_FACTORY_MIX_SAMPLE_JSON: &str =
    include_str!("../assets/lp.freeze.v1/lp_factory_mix_regression_sample/sample.json");
pub const HALA_OPTIM_LP_TEACHING_TEMPLATE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/templates/lp_teaching_template/template_bundle.json"
);
pub const HALA_OPTIM_LP_QP_RESEARCH_TEMPLATE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/templates/qp_research_reproduction_template/template_bundle.json"
);
pub const HALA_OPTIM_LP_TEACHING_CASE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/acceptance_cases/lp_teaching_sample/case_bundle.json"
);
pub const HALA_OPTIM_LP_DENSE_REGRESSION_CASE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/acceptance_cases/lp_dense_regression_sample/case_bundle.json"
);
pub const HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_CASE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/acceptance_cases/lp_sparse_load_regression_sample/case_bundle.json"
);
pub const HALA_OPTIM_LP_FACTORY_MIX_CASE_BUNDLE_JSON: &str = include_str!(
    "../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/acceptance_cases/lp_factory_mix_regression_sample/case_bundle.json"
);
pub const HALA_OPTIM_LP_FROZEN_ASSET_NAMES: [&str; 26] = [
    "foundation_packet",
    "formal_objects",
    "workflow_contracts",
    "acceptance_gates",
    "acceptance_report",
    "template_assets",
    "template_bundles",
    "stage_deliverables",
    "promotion_rules",
    "capability_contracts",
    "external_bridge_plan",
    "first_usable_readiness_report",
    "workspace_routes",
    "workspace_entry",
    "asset_catalog",
    "foundation_bundle",
    "lp_teaching_sample",
    "lp_dense_regression_sample",
    "lp_sparse_load_regression_sample",
    "lp_factory_mix_regression_sample",
    "lp_teaching_template_bundle",
    "qp_research_reproduction_template_bundle",
    "lp_teaching_case_bundle",
    "lp_dense_regression_case_bundle",
    "lp_sparse_load_regression_case_bundle",
    "lp_factory_mix_case_bundle",
];

pub fn hala_optim_lp_frozen_asset(name: &str) -> Option<&'static str> {
    match name {
        "foundation_packet" => Some(HALA_OPTIM_LP_FOUNDATION_PACKET_JSON),
        "formal_objects" => Some(HALA_OPTIM_LP_FORMAL_OBJECTS_JSON),
        "workflow_contracts" => Some(HALA_OPTIM_LP_WORKFLOW_CONTRACTS_JSON),
        "acceptance_gates" => Some(HALA_OPTIM_LP_ACCEPTANCE_GATES_JSON),
        "acceptance_report" => Some(HALA_OPTIM_LP_ACCEPTANCE_REPORT_JSON),
        "template_assets" => Some(HALA_OPTIM_LP_TEMPLATE_ASSETS_JSON),
        "template_bundles" => Some(HALA_OPTIM_LP_TEMPLATE_BUNDLES_JSON),
        "stage_deliverables" => Some(HALA_OPTIM_LP_STAGE_DELIVERABLES_JSON),
        "promotion_rules" => Some(HALA_OPTIM_LP_PROMOTION_RULES_JSON),
        "capability_contracts" => Some(HALA_OPTIM_LP_CAPABILITY_CONTRACTS_JSON),
        "external_bridge_plan" => Some(HALA_OPTIM_LP_EXTERNAL_BRIDGE_PLAN_JSON),
        "first_usable_readiness_report" => Some(HALA_OPTIM_LP_FIRST_USABLE_READINESS_REPORT_JSON),
        "workspace_routes" => Some(HALA_OPTIM_LP_WORKSPACE_ROUTES_JSON),
        "workspace_entry" => Some(HALA_OPTIM_LP_WORKSPACE_ENTRY_JSON),
        "asset_catalog" => Some(HALA_OPTIM_LP_ASSET_CATALOG_JSON),
        "foundation_bundle" => Some(HALA_OPTIM_LP_FOUNDATION_BUNDLE_JSON),
        "lp_teaching_sample" => Some(HALA_OPTIM_LP_TEACHING_SAMPLE_JSON),
        "lp_dense_regression_sample" => Some(HALA_OPTIM_LP_DENSE_REGRESSION_SAMPLE_JSON),
        "lp_sparse_load_regression_sample" => {
            Some(HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_SAMPLE_JSON)
        }
        "lp_factory_mix_regression_sample" => Some(HALA_OPTIM_LP_FACTORY_MIX_SAMPLE_JSON),
        "lp_teaching_template_bundle" => Some(HALA_OPTIM_LP_TEACHING_TEMPLATE_BUNDLE_JSON),
        "qp_research_reproduction_template_bundle" => {
            Some(HALA_OPTIM_LP_QP_RESEARCH_TEMPLATE_BUNDLE_JSON)
        }
        "lp_teaching_case_bundle" => Some(HALA_OPTIM_LP_TEACHING_CASE_BUNDLE_JSON),
        "lp_dense_regression_case_bundle" => Some(HALA_OPTIM_LP_DENSE_REGRESSION_CASE_BUNDLE_JSON),
        "lp_sparse_load_regression_case_bundle" => {
            Some(HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_CASE_BUNDLE_JSON)
        }
        "lp_factory_mix_case_bundle" => Some(HALA_OPTIM_LP_FACTORY_MIX_CASE_BUNDLE_JSON),
        _ => None,
    }
}

pub fn hala_optim_lp_frozen_asset_json(name: &str) -> Option<&'static str> {
    hala_optim_lp_frozen_asset(name)
}

const LP_VERSION_TAG: &str = "hala.optim.lp.freeze.v1";
const LP_FOUNDATION_PACKET: &str = "P1-LP-001";
const LP_MODEL_PACKET: &str = "P1-LP-MODEL-001";
const LP_RESULT_PACKET: &str = "P1-LP-RESULT-001";
const LP_SAMPLE_PACKET: &str = "P1-LP-SAMPLE-001";
const LP_LOG_PACKET: &str = "P1-LP-LOG-001";
const LP_FOUNDATION_ASSET_PATH: &str = "foundation_bundle/foundation_packet";
const LP_FORMAL_OBJECTS_ASSET_PATH: &str = "foundation_bundle/formal_objects";
const LP_WORKFLOWS_ASSET_PATH: &str = "foundation_bundle/workflow_contracts";
const LP_ACCEPTANCE_GATES_ASSET_PATH: &str = "foundation_bundle/acceptance_gates";
const LP_ACCEPTANCE_REPORT_ID: &str = "acceptance_report.lp.foundation";
const LP_ACCEPTANCE_REPORT_ASSET_PATH: &str = "foundation_bundle/acceptance_report";
const LP_TEMPLATE_ASSET_PATH: &str = "foundation_bundle/template_assets";
const LP_TEMPLATE_BUNDLES_ASSET_PATH: &str = "foundation_bundle/template_bundles";
const LP_STAGE_DELIVERABLES_ASSET_PATH: &str = "foundation_bundle/stage_deliverables";
const LP_PROMOTION_RULES_ASSET_PATH: &str = "foundation_bundle/promotion_rules";
const LP_CAPABILITY_CONTRACTS_ASSET_PATH: &str = "foundation_bundle/capability_contracts";
const LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH: &str = "foundation_bundle/external_bridge_plan";
const LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH: &str =
    "foundation_bundle/first_usable_readiness_report";
const LP_WORKSPACE_ROUTES_ASSET_PATH: &str = "foundation_bundle/workspace_routes";
const LP_ASSET_CATALOG_PATH: &str = "foundation_bundle/asset_catalog";
const LP_FOUNDATION_BUNDLE_ASSET_PATH: &str = "foundation_bundle";
const LP_MODEL_ASSET_PATH: &str = "optimization_result_object_pack/lp_model_object";
const LP_ARCHIVE_ASSET_PATH: &str = "model_and_solve_log_cache_bundle/constraint_matrix_archive";
const LP_BASIS_ASSET_PATH: &str = "optimization_result_object_pack/basis_record";
const LP_OPTIMALITY_ASSET_PATH: &str = "optimization_result_object_pack/optimality_report";
const LP_RESULT_ASSET_PATH: &str = "optimization_result_object_pack/result_object_bundle";
const LP_LOG_ASSET_PATH: &str = "model_and_solve_log_cache_bundle/solve_log_cache_bundle";
const LP_SAMPLE_ASSET_ROOT: &str = "industrial_case_and_regression_sample_bundle";
const LP_ACCEPTANCE_CASE_ASSET_ROOT: &str =
    "industrial_case_and_regression_sample_bundle/acceptance_cases";
const LP_WORKSPACE_ENTRY_ID: &str = "workspace_entry.lp.foundation";
const LP_WORKSPACE_ENTRY_ASSET_PATH: &str = "desktop_shell.workspace/lp_foundation_workspace_entry";
const LP_WORKSPACE_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];
const LP_PUBLIC_OPERATIONS: [&str; 9] = [
    "lp_model_object",
    "constraint_matrix_archive",
    "basis_record",
    "optimality_report",
    "result_object_bundle",
    "solve_log_cache_bundle",
    "regression_sample_bundle",
    "acceptance_report",
    "workspace_entry",
];
const LP_PUBLIC_CAPABILITIES: [&str; 13] = [
    "formal_lp_model_object",
    "formal_constraint_matrix_archive",
    "formal_basis_record",
    "formal_optimality_report",
    "workflow_optimization_object_modeling_and_constraint_boundary_confirmation",
    "workflow_problem_data_preparation_and_model_loading",
    "workflow_solver_selection_and_stopping_criteria_configuration",
    "public_linear_programming_teaching_template",
    "public_lp_regression_sample_bundle",
    "lp_acceptance_report",
    "lp_workspace_entry",
    "foundation_stage_deliverables",
    "lp_workspace_entry_routes",
];
const LP_CAPABILITY_REVISED_SIMPLEX: &str = "revised_simplex_profile";
const LP_CAPABILITY_INTERIOR_POINT: &str = "interior_point_profile";
const LP_CAPABILITY_QP_RESEARCH_TEMPLATE: &str = "qp_research_reproduction_template";
const LP_CAPABILITY_AVX2_BATCH: &str = "avx2_small_lp_qp_batch_candidate";
const LP_CAPABILITY_AVX512_BATCH: &str = "avx512_dense_constraint_gradient_candidate";
const LP_CAPABILITY_CUDA_SUBPROBLEM: &str = "cuda_subproblem_parallel_candidate";
const LP_CAPABILITY_EXTERNAL_BRIDGE: &str = "external_bridge_exit_plan";
const LP_CAPABILITY_FROZEN_OBJECTS: &str = "lp_frozen_objects";
const LP_CAPABILITY_RESULT_AND_LOG_ASSET_PACKS: &str = "result_and_log_asset_packs";
const LP_INTERNAL_VALIDATION_ONLY: [&str; 7] = [
    LP_CAPABILITY_REVISED_SIMPLEX,
    LP_CAPABILITY_INTERIOR_POINT,
    LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
    LP_CAPABILITY_AVX2_BATCH,
    LP_CAPABILITY_AVX512_BATCH,
    LP_CAPABILITY_CUDA_SUBPROBLEM,
    LP_CAPABILITY_EXTERNAL_BRIDGE,
];
const LP_INTERNAL_VALIDATION_CAPABILITIES: [&str; 10] = [
    LP_CAPABILITY_REVISED_SIMPLEX,
    LP_CAPABILITY_INTERIOR_POINT,
    LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
    "matlab_optimization_toolbox_workflow_reference",
    "gurobi_capability_threshold",
    "cplex_result_interpretation_threshold",
    LP_CAPABILITY_AVX2_BATCH,
    LP_CAPABILITY_AVX512_BATCH,
    LP_CAPABILITY_CUDA_SUBPROBLEM,
    LP_CAPABILITY_EXTERNAL_BRIDGE,
];
const LP_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];
const LP_REFERENCE_PROFILES: [&str; 3] = [
    "matlab_optimization_toolbox_workflow_reference",
    "gurobi_capability_threshold",
    "cplex_result_interpretation_threshold",
];
const LP_HARDWARE_EVALUATION_LANES: [&str; 4] = [
    "scalar_frozen_path",
    LP_CAPABILITY_AVX2_BATCH,
    LP_CAPABILITY_AVX512_BATCH,
    LP_CAPABILITY_CUDA_SUBPROBLEM,
];
const LP_AUDIENCE: [&str; 2] = [
    "optimization_solver_algorithm_engineer",
    "optimization_solver_application_researcher",
];
const LP_WORKSPACE_PACKAGE_KINDS: [&str; 3] = [
    "optimization_result_object_pack",
    "model_and_solve_log_cache_bundle",
    "industrial_case_and_regression_sample_bundle",
];
const LP_WORKSPACE_REQUIRED_OBJECTS: [&str; 6] = [
    "lp_model_object",
    "constraint_matrix_archive",
    "basis_record",
    "optimality_report",
    "result_object_bundle",
    "solve_log_cache_bundle",
];
const LP_STAGE_FOUNDATION_FROZEN: &str = "foundation_frozen";
const LP_STAGE_FIRST_USABLE: &str = "first_usable_capability";
const LP_STAGE_CROSS_MODULE: &str = "cross_module_coordination";
const LP_STAGE_PERFORMANCE_CLOSURE: &str = "performance_closure";
const LP_TARGET_FIRST_USABLE_MAINLINE: &str = "first_usable_mainline";
const LP_TARGET_PUBLIC_MAINLINE: &str = "public_mainline";
const LP_TARGET_PERFORMANCE_PROMOTED: &str = "performance_promoted";
const LP_STAGE_EXIT_CRITERIA: [&str; 4] = [
    "lp_model_object, constraint_matrix_archive, basis_record, and optimality_report remain schema-stable across long-horizon regression",
    "all three public workflows execute through shared runtime diagnostics and self-developed LP solver paths",
    "result_object_bundle, solve_log_cache_bundle, regression_sample_bundle, acceptance_report, and workspace_entry enter desktop shell workspace, task scheduler, and project space through formal routes",
    "internal-validation profiles and bridge policies remain scoped until their promotion rules are satisfied",
];
const LP_SHARED_FOUNDATION_ALIGNMENT: [(&str, &str); 5] = [
    (
        "runtime_error_model",
        "LP keeps the unified runtime error model and diagnostic tags as the only public failure semantics",
    ),
    (
        "allocator_and_object_pool",
        "LP model objects, basis records, and solve-log caches stay on the shared allocator and object pool path",
    ),
    (
        "array_tensor_sparse_container",
        "constraint archives and solver staging buffers must reuse shared array, tensor, and sparse containers",
    ),
    (
        "numeric_special_core",
        "reduced-cost, feasibility, and report calculations must continue through the shared numeric and special-function core",
    ),
    (
        "task_scheduler_and_workspace",
        "result objects, log bundles, acceptance reports, and sample packs must enter desktop shell, task scheduler, and project space through one formal workspace entry and route set",
    ),
];
const LP_REFERENCE_ALIGNMENT_WORKFLOW_REFERENCE: &str = "MATLAB Optimization Toolbox";
const LP_REFERENCE_ALIGNMENT_CAPABILITY_THRESHOLDS: [&str; 2] = ["Gurobi", "CPLEX"];
const LP_REFERENCE_ALIGNMENT_IMPLEMENTATION_POLICY: &str = "self_developed_primary";
const LP_EXTERNAL_BRIDGE_SCOPE: &str = "internal_validation_only";
const LP_EXTERNAL_BRIDGE_REPLACEMENT_PLAN: &str =
    "replace_external_bridge_with_self_developed_lp_qp_assets_before_first_usable_capability";
const LP_EXTERNAL_BRIDGE_EXIT_CONDITION: &str =
    "all_public_workflows_run_through_hala_lp_frozen_objects_and_self_developed_solver_paths";

#[derive(Clone, Debug)]
pub struct OptimResult {
    pub x: Vec<f64>,
    pub fun: f64,
    pub nit: usize,
    pub nfev: usize,
    pub success: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LpCommitment {
    Public,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LpConstraintType {
    Le,
    Ge,
    Eq,
    Range,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LpGateDimension {
    FunctionalCompleteness,
    NumericalStability,
    PerformanceCeiling,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LpFrozenAssetFile {
    pub asset_name: &'static str,
    pub relative_path: &'static str,
    pub logical_asset_id: &'static str,
    pub asset_kind: &'static str,
    pub packet: &'static str,
    pub commitment: LpCommitment,
    pub stage: &'static str,
    pub contents: &'static str,
}

pub const HALA_OPTIM_LP_FORMAL_FROZEN_ASSETS: [LpFrozenAssetFile; 48] = [
    LpFrozenAssetFile {
        asset_name: "foundation_packet_packet",
        relative_path: "foundation_bundle/foundation_packet/packet.json",
        logical_asset_id: "foundation_packet",
        asset_kind: "foundation_packet_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FOUNDATION_PACKET_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_objects_catalog",
        relative_path: "foundation_bundle/formal_objects/catalog.json",
        logical_asset_id: "formal_objects",
        asset_kind: "formal_object_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_OBJECTS_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "workflow_contracts_catalog",
        relative_path: "foundation_bundle/workflow_contracts/catalog.json",
        logical_asset_id: "workflow_contracts",
        asset_kind: "workflow_contract_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_WORKFLOW_CONTRACTS_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "acceptance_gates_catalog",
        relative_path: "foundation_bundle/acceptance_gates/catalog.json",
        logical_asset_id: "acceptance_gates",
        asset_kind: "acceptance_gate_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_ACCEPTANCE_GATES_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "acceptance_report_report",
        relative_path: "foundation_bundle/acceptance_report/report.json",
        logical_asset_id: "acceptance_report",
        asset_kind: "acceptance_report_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_ACCEPTANCE_REPORT_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "template_assets_catalog",
        relative_path: "foundation_bundle/template_assets/catalog.json",
        logical_asset_id: "template_assets",
        asset_kind: "template_asset_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_TEMPLATE_ASSETS_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "template_bundles_catalog",
        relative_path: "foundation_bundle/template_bundles/catalog.json",
        logical_asset_id: "template_bundles",
        asset_kind: "template_bundle_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_TEMPLATE_BUNDLES_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "stage_deliverables_catalog",
        relative_path: "foundation_bundle/stage_deliverables/catalog.json",
        logical_asset_id: "stage_deliverables",
        asset_kind: "stage_deliverable_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_STAGE_DELIVERABLES_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "promotion_rules_catalog",
        relative_path: "foundation_bundle/promotion_rules/catalog.json",
        logical_asset_id: "promotion_rules",
        asset_kind: "capability_promotion_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_PROMOTION_RULES_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "capability_contracts_catalog",
        relative_path: "foundation_bundle/capability_contracts/catalog.json",
        logical_asset_id: "capability_contracts",
        asset_kind: "capability_contract_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_CAPABILITY_CONTRACTS_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "external_bridge_plan_plan",
        relative_path: "foundation_bundle/external_bridge_plan/plan.json",
        logical_asset_id: "external_bridge_plan",
        asset_kind: "external_bridge_plan_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::InternalValidation,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_EXTERNAL_BRIDGE_PLAN_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "first_usable_readiness_report_report",
        relative_path: "foundation_bundle/first_usable_readiness_report/report.json",
        logical_asset_id: "first_usable_readiness_report",
        asset_kind: "stage_readiness_report_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::InternalValidation,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FIRST_USABLE_READINESS_REPORT_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "workspace_routes_catalog",
        relative_path: "foundation_bundle/workspace_routes/catalog.json",
        logical_asset_id: "workspace_routes",
        asset_kind: "workspace_route_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_WORKSPACE_ROUTES_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "asset_catalog_catalog",
        relative_path: "foundation_bundle/asset_catalog/catalog.json",
        logical_asset_id: "asset_catalog",
        asset_kind: "asset_catalog_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_ASSET_CATALOG_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "foundation_bundle_bundle",
        relative_path: "foundation_bundle/bundle.json",
        logical_asset_id: "foundation_bundle",
        asset_kind: "foundation_bundle_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FOUNDATION_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "workspace_entry_entry",
        relative_path: "desktop_shell.workspace/lp_foundation_workspace_entry/entry.json",
        logical_asset_id: "workspace_entry",
        asset_kind: "workspace_entry_file",
        packet: LP_FOUNDATION_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_WORKSPACE_ENTRY_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_lp_model_object",
        relative_path: "optimization_result_object_pack/lp_model_object/object.json",
        logical_asset_id: "lp_model_object",
        asset_kind: "lp_model_object_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_MODEL_OBJECT_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_constraint_matrix_archive",
        relative_path: "model_and_solve_log_cache_bundle/constraint_matrix_archive/archive.json",
        logical_asset_id: "constraint_matrix_archive",
        asset_kind: "constraint_matrix_archive_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_ARCHIVE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_basis_record",
        relative_path: "optimization_result_object_pack/basis_record/record.json",
        logical_asset_id: "basis_record",
        asset_kind: "basis_record_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_BASIS_RECORD_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_optimality_report",
        relative_path: "optimization_result_object_pack/optimality_report/report.json",
        logical_asset_id: "optimality_report",
        asset_kind: "optimality_report_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_OPTIMALITY_REPORT_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_result_object_bundle",
        relative_path: "optimization_result_object_pack/result_object_bundle/bundle.json",
        logical_asset_id: "result_object_bundle",
        asset_kind: "result_object_bundle_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_RESULT_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "formal_solve_log_cache_bundle",
        relative_path: "model_and_solve_log_cache_bundle/solve_log_cache_bundle/bundle.json",
        logical_asset_id: "solve_log_cache_bundle",
        asset_kind: "solve_log_cache_bundle_file",
        packet: LP_LOG_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FORMAL_SOLVE_LOG_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_template_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/templates/lp_teaching_template/template_bundle.json",
        logical_asset_id: "lp_teaching_template",
        asset_kind: "template_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_TEACHING_TEMPLATE_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "qp_research_reproduction_template_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/templates/qp_research_reproduction_template/template_bundle.json",
        logical_asset_id: "qp_research_reproduction_template",
        asset_kind: "template_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::InternalValidation,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_QP_RESEARCH_TEMPLATE_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_sample",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample/sample.json",
        logical_asset_id: "lp_teaching_sample",
        asset_kind: "regression_sample_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_TEACHING_SAMPLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_model",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample/model.json",
        logical_asset_id: "lp_model_object",
        asset_kind: "lp_model_object_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_teaching_sample/model.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_result",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample/result.json",
        logical_asset_id: "result_object_bundle",
        asset_kind: "result_object_bundle_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_teaching_sample/result.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_solve_log",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample/solve_log.json",
        logical_asset_id: "solve_log_cache_bundle",
        asset_kind: "solve_log_cache_bundle_file",
        packet: LP_LOG_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_teaching_sample/solve_log.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_acceptance",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample/acceptance.json",
        logical_asset_id: "acceptance_result",
        asset_kind: "acceptance_result_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_teaching_sample/acceptance.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_teaching_sample_case_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/acceptance_cases/lp_teaching_sample/case_bundle.json",
        logical_asset_id: "lp_teaching_sample_acceptance_case_bundle",
        asset_kind: "acceptance_case_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_TEACHING_CASE_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_sample",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/sample.json",
        logical_asset_id: "lp_dense_regression_sample",
        asset_kind: "regression_sample_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_DENSE_REGRESSION_SAMPLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_model",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/model.json",
        logical_asset_id: "lp_model_object",
        asset_kind: "lp_model_object_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/model.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_result",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/result.json",
        logical_asset_id: "result_object_bundle",
        asset_kind: "result_object_bundle_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/result.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_solve_log",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/solve_log.json",
        logical_asset_id: "solve_log_cache_bundle",
        asset_kind: "solve_log_cache_bundle_file",
        packet: LP_LOG_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/solve_log.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_acceptance",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/acceptance.json",
        logical_asset_id: "acceptance_result",
        asset_kind: "acceptance_result_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_dense_regression_sample/acceptance.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_dense_regression_sample_case_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/acceptance_cases/lp_dense_regression_sample/case_bundle.json",
        logical_asset_id: "lp_dense_regression_sample_acceptance_case_bundle",
        asset_kind: "acceptance_case_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_DENSE_REGRESSION_CASE_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_sample",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/sample.json",
        logical_asset_id: "lp_sparse_load_regression_sample",
        asset_kind: "regression_sample_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_SAMPLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_model",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/model.json",
        logical_asset_id: "lp_model_object",
        asset_kind: "lp_model_object_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/model.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_result",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/result.json",
        logical_asset_id: "result_object_bundle",
        asset_kind: "result_object_bundle_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/result.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_solve_log",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/solve_log.json",
        logical_asset_id: "solve_log_cache_bundle",
        asset_kind: "solve_log_cache_bundle_file",
        packet: LP_LOG_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/solve_log.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_acceptance",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/acceptance.json",
        logical_asset_id: "acceptance_result",
        asset_kind: "acceptance_result_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/acceptance.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_sparse_load_regression_sample_case_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/acceptance_cases/lp_sparse_load_regression_sample/case_bundle.json",
        logical_asset_id: "lp_sparse_load_regression_sample_acceptance_case_bundle",
        asset_kind: "acceptance_case_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_SPARSE_LOAD_REGRESSION_CASE_BUNDLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_sample",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/sample.json",
        logical_asset_id: "lp_factory_mix_regression_sample",
        asset_kind: "regression_sample_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FACTORY_MIX_SAMPLE_JSON,
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_model",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/model.json",
        logical_asset_id: "lp_model_object",
        asset_kind: "lp_model_object_file",
        packet: LP_MODEL_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/model.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_result",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/result.json",
        logical_asset_id: "result_object_bundle",
        asset_kind: "result_object_bundle_file",
        packet: LP_RESULT_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/result.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_solve_log",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/solve_log.json",
        logical_asset_id: "solve_log_cache_bundle",
        asset_kind: "solve_log_cache_bundle_file",
        packet: LP_LOG_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/solve_log.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_acceptance",
        relative_path: "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/acceptance.json",
        logical_asset_id: "acceptance_result",
        asset_kind: "acceptance_result_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: include_str!("../assets/lp.freeze.v1/industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample/acceptance.json"),
    },
    LpFrozenAssetFile {
        asset_name: "lp_factory_mix_regression_sample_case_bundle",
        relative_path: "industrial_case_and_regression_sample_bundle/acceptance_cases/lp_factory_mix_regression_sample/case_bundle.json",
        logical_asset_id: "lp_factory_mix_regression_sample_acceptance_case_bundle",
        asset_kind: "acceptance_case_bundle_file",
        packet: LP_SAMPLE_PACKET,
        commitment: LpCommitment::Public,
        stage: "foundation_frozen",
        contents: HALA_OPTIM_LP_FACTORY_MIX_CASE_BUNDLE_JSON,
    },
];

pub fn hala_optim_lp_formal_frozen_assets() -> &'static [LpFrozenAssetFile] {
    &HALA_OPTIM_LP_FORMAL_FROZEN_ASSETS
}

pub fn hala_optim_lp_formal_frozen_asset(name: &str) -> Option<&'static LpFrozenAssetFile> {
    HALA_OPTIM_LP_FORMAL_FROZEN_ASSETS
        .iter()
        .find(|asset| asset.asset_name == name)
}

fn hala_optim_lp_checked_in_alias_relative_path(relative_path: &str) -> Option<&'static str> {
    let asset_name = match relative_path {
        "foundation_packet.json" => "foundation_packet_packet",
        "formal_objects.json" => "formal_objects_catalog",
        "workflow_contracts.json" => "workflow_contracts_catalog",
        "acceptance_gates.json" => "acceptance_gates_catalog",
        "acceptance_report.json" => "acceptance_report_report",
        "template_assets.json" => "template_assets_catalog",
        "template_bundles.json" => "template_bundles_catalog",
        "stage_deliverables.json" => "stage_deliverables_catalog",
        "promotion_rules.json" => "promotion_rules_catalog",
        "capability_contracts.json" => "capability_contracts_catalog",
        "external_bridge_plan.json" => "external_bridge_plan_plan",
        "first_usable_readiness_report.json" => "first_usable_readiness_report_report",
        "workspace_routes.json" => "workspace_routes_catalog",
        "workspace_entry.json" => "workspace_entry_entry",
        "asset_catalog.json" => "asset_catalog_catalog",
        "foundation_bundle.json" => "foundation_bundle_bundle",
        "lp_teaching_sample/sample.json" => "lp_teaching_sample_sample",
        "lp_teaching_sample/model.json" => "lp_teaching_sample_model",
        "lp_teaching_sample/result.json" => "lp_teaching_sample_result",
        "lp_teaching_sample/solve_log.json" => "lp_teaching_sample_solve_log",
        "lp_teaching_sample/acceptance.json" => "lp_teaching_sample_acceptance",
        "lp_dense_regression_sample/sample.json" => "lp_dense_regression_sample_sample",
        "lp_dense_regression_sample/model.json" => "lp_dense_regression_sample_model",
        "lp_dense_regression_sample/result.json" => "lp_dense_regression_sample_result",
        "lp_dense_regression_sample/solve_log.json" => "lp_dense_regression_sample_solve_log",
        "lp_dense_regression_sample/acceptance.json" => "lp_dense_regression_sample_acceptance",
        "lp_sparse_load_regression_sample/sample.json" => "lp_sparse_load_regression_sample_sample",
        "lp_sparse_load_regression_sample/model.json" => "lp_sparse_load_regression_sample_model",
        "lp_sparse_load_regression_sample/result.json" => "lp_sparse_load_regression_sample_result",
        "lp_sparse_load_regression_sample/solve_log.json" => {
            "lp_sparse_load_regression_sample_solve_log"
        }
        "lp_sparse_load_regression_sample/acceptance.json" => {
            "lp_sparse_load_regression_sample_acceptance"
        }
        "lp_factory_mix_regression_sample/sample.json" => "lp_factory_mix_regression_sample_sample",
        "lp_factory_mix_regression_sample/model.json" => "lp_factory_mix_regression_sample_model",
        "lp_factory_mix_regression_sample/result.json" => "lp_factory_mix_regression_sample_result",
        "lp_factory_mix_regression_sample/solve_log.json" => {
            "lp_factory_mix_regression_sample_solve_log"
        }
        "lp_factory_mix_regression_sample/acceptance.json" => {
            "lp_factory_mix_regression_sample_acceptance"
        }
        _ => return None,
    };

    hala_optim_lp_formal_frozen_asset(asset_name).map(|asset| asset.relative_path)
}

fn hala_optim_lp_formal_frozen_asset_relative_path_key(relative_path: &str) -> Cow<'_, str> {
    if relative_path.contains('\\') {
        Cow::Owned(relative_path.replace('\\', "/"))
    } else {
        Cow::Borrowed(relative_path)
    }
}

pub fn hala_optim_lp_formal_frozen_asset_by_relative_path(
    relative_path: &str,
) -> Option<&'static LpFrozenAssetFile> {
    let relative_path_key = hala_optim_lp_formal_frozen_asset_relative_path_key(relative_path);
    let resolved_relative_path =
        hala_optim_lp_checked_in_alias_relative_path(relative_path_key.as_ref())
            .unwrap_or(relative_path_key.as_ref());

    HALA_OPTIM_LP_FORMAL_FROZEN_ASSETS.iter().find(|asset| {
        hala_optim_lp_formal_frozen_asset_relative_path_key(asset.relative_path).as_ref()
            == resolved_relative_path
    })
}

pub fn hala_optim_lp_formal_frozen_asset_json(name: &str) -> Option<&'static str> {
    hala_optim_lp_formal_frozen_asset(name).map(|asset| asset.contents)
}

pub fn hala_optim_lp_formal_frozen_asset_json_by_relative_path(
    relative_path: &str,
) -> Option<&'static str> {
    hala_optim_lp_formal_frozen_asset_by_relative_path(relative_path).map(|asset| asset.contents)
}

pub fn hala_optim_lp_formal_frozen_assets_by_logical_id(
    logical_asset_id: &str,
) -> Vec<&'static LpFrozenAssetFile> {
    HALA_OPTIM_LP_FORMAL_FROZEN_ASSETS
        .iter()
        .filter(|asset| asset.logical_asset_id == logical_asset_id)
        .collect()
}

pub fn hala_optim_lp_formal_frozen_asset_jsons_by_logical_id(
    logical_asset_id: &str,
) -> Vec<&'static str> {
    hala_optim_lp_formal_frozen_assets_by_logical_id(logical_asset_id)
        .into_iter()
        .map(|asset| asset.contents)
        .collect()
}

pub fn hala_optim_lp_checked_in_asset_root() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("assets")
        .join("lp.freeze.v1")
}

fn hala_optim_lp_asset_kind_file_names(asset_kind: &str) -> &'static [&'static str] {
    match asset_kind {
        "foundation_packet" => &["packet.json"],
        "formal_object_catalog" => &["catalog.json"],
        "lp_model_object" => &["object.json"],
        "constraint_matrix_archive" => &["archive.json"],
        "basis_record" => &["record.json"],
        "optimality_report" => &["report.json"],
        "result_object_bundle" => &["bundle.json"],
        "solve_log_cache_bundle" => &["bundle.json"],
        "workflow_contract_catalog" => &["catalog.json"],
        "acceptance_gate_catalog" => &["catalog.json"],
        "acceptance_report" => &["report.json"],
        "template_asset_catalog" => &["catalog.json"],
        "template_bundle_catalog" => &["catalog.json"],
        "stage_deliverable_catalog" => &["catalog.json"],
        "capability_promotion_catalog" => &["catalog.json"],
        "capability_contract_catalog" => &["catalog.json"],
        "external_bridge_plan" => &["plan.json"],
        "stage_readiness_report" => &["report.json"],
        "workspace_route_catalog" => &["catalog.json"],
        "workspace_entry" => &["entry.json"],
        "asset_catalog" => &["catalog.json"],
        "foundation_bundle" => &["bundle.json"],
        "template_bundle" => &["template_bundle.json"],
        "regression_sample_bundle" => &[
            "sample.json",
            "model.json",
            "result.json",
            "solve_log.json",
            "acceptance.json",
        ],
        "acceptance_case_bundle" => &["case_bundle.json"],
        _ => &[],
    }
}

fn hala_optim_lp_top_level_mirrored_asset_kind(asset_kind: &str) -> bool {
    asset_kind == "regression_sample_bundle"
}

fn hala_optim_lp_default_asset_file_path_index() -> BTreeMap<String, (String, &'static str)> {
    let mut index = BTreeMap::new();

    for record in lp_asset_records() {
        for file_name in hala_optim_lp_asset_kind_file_names(record.asset_kind) {
            let canonical_key = hala_optim_lp_formal_frozen_asset_relative_path_key(&format!(
                "{}/{}",
                record.asset_path, file_name
            ))
            .into_owned();
            index.insert(canonical_key, (record.asset_id.clone(), *file_name));

            if hala_optim_lp_top_level_mirrored_asset_kind(record.asset_kind) {
                let mirror_key = hala_optim_lp_formal_frozen_asset_relative_path_key(&format!(
                    "{}/{}",
                    record.asset_id, file_name
                ))
                .into_owned();
                index.insert(mirror_key, (record.asset_id.clone(), *file_name));
            }
        }
    }

    index
}

fn hala_optim_lp_extract_top_level_json_objects(contents: &str) -> Vec<&str> {
    let mut objects = Vec::new();
    let mut start = None;
    let mut depth = 0usize;
    let mut in_string = false;
    let mut escaped = false;

    for (index, ch) in contents.char_indices() {
        if in_string {
            if escaped {
                escaped = false;
                continue;
            }
            if ch == '\\' {
                escaped = true;
            } else if ch == '"' {
                in_string = false;
            }
            continue;
        }

        match ch {
            '"' => in_string = true,
            '{' => {
                if depth == 0 {
                    start = Some(index);
                }
                depth += 1;
            }
            '}' => {
                if depth == 0 {
                    continue;
                }
                depth -= 1;
                if depth == 0 {
                    if let Some(begin) = start {
                        objects.push(&contents[begin..=index]);
                    }
                    start = None;
                }
            }
            _ => {}
        }
    }

    objects
}

fn hala_optim_lp_read_asset_catalog_paths(root: &Path) -> Option<BTreeMap<String, String>> {
    let catalog_paths = [
        root.join("foundation_bundle/asset_catalog/catalog.json"),
        root.join("asset_catalog.json"),
    ];

    for catalog_path in catalog_paths {
        let contents = match fs::read_to_string(&catalog_path) {
            Ok(contents) => contents,
            Err(_) => continue,
        };
        let mut records = BTreeMap::new();
        for object in hala_optim_lp_extract_top_level_json_objects(&contents) {
            let Some(asset_id) = lp_extract_json_string_field(object, "asset_id") else {
                continue;
            };
            let Some(asset_path) = lp_extract_json_string_field(object, "asset_path") else {
                continue;
            };
            records.insert(asset_id, asset_path);
        }
        return Some(records);
    }

    None
}

fn hala_optim_lp_checked_in_asset_path(relative_path: &str, asset_root: Option<&Path>) -> PathBuf {
    let normalized_relative_path =
        hala_optim_lp_formal_frozen_asset_relative_path_key(relative_path);
    let resolved_relative_path = hala_optim_lp_checked_in_alias_relative_path(
        normalized_relative_path.as_ref(),
    )
    .unwrap_or(normalized_relative_path.as_ref());
    let root = asset_root
        .map(Path::to_path_buf)
        .unwrap_or_else(hala_optim_lp_checked_in_asset_root);

    let Some(asset_root) = asset_root else {
        return root.join(resolved_relative_path);
    };

    let default_index = hala_optim_lp_default_asset_file_path_index();
    let Some((asset_id, file_name)) = default_index.get(resolved_relative_path) else {
        return root.join(resolved_relative_path);
    };

    let Some(catalog_records) = hala_optim_lp_read_asset_catalog_paths(asset_root) else {
        return root.join(resolved_relative_path);
    };
    let Some(asset_path) = catalog_records.get(asset_id) else {
        return root.join(resolved_relative_path);
    };

    root.join(asset_path).join(file_name)
}

fn hala_optim_lp_read_checked_in_asset(
    relative_path: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<String> {
    fs::read_to_string(hala_optim_lp_checked_in_asset_path(
        relative_path,
        asset_root,
    ))
}

pub fn hala_optim_lp_load_formal_frozen_asset(
    name: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<Option<String>> {
    let entry = match hala_optim_lp_formal_frozen_asset(name) {
        Some(entry) => entry,
        None => return Ok(None),
    };
    hala_optim_lp_read_checked_in_asset(entry.relative_path, asset_root).map(Some)
}

pub fn hala_optim_lp_load_formal_frozen_asset_by_relative_path(
    relative_path: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<Option<String>> {
    let entry = match hala_optim_lp_formal_frozen_asset_by_relative_path(relative_path) {
        Some(entry) => entry,
        None => return Ok(None),
    };
    hala_optim_lp_read_checked_in_asset(entry.relative_path, asset_root).map(Some)
}

pub fn hala_optim_lp_load_formal_frozen_assets_by_logical_id(
    logical_asset_id: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<Vec<String>> {
    hala_optim_lp_formal_frozen_assets_by_logical_id(logical_asset_id)
        .into_iter()
        .map(|entry| hala_optim_lp_read_checked_in_asset(entry.relative_path, asset_root))
        .collect()
}

fn hala_optim_lp_archive_formal_frozen_asset_entry(
    entry: &LpFrozenAssetFile,
    root: &Path,
) -> io::Result<PathBuf> {
    let path = root.join(entry.relative_path);
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&path, entry.contents)?;
    Ok(path)
}

pub fn hala_optim_lp_archive_formal_frozen_asset<P: AsRef<Path>>(
    name: &str,
    root: P,
) -> io::Result<Option<PathBuf>> {
    let entry = match hala_optim_lp_formal_frozen_asset(name) {
        Some(entry) => entry,
        None => return Ok(None),
    };
    hala_optim_lp_archive_formal_frozen_asset_entry(entry, root.as_ref()).map(Some)
}

pub fn hala_optim_lp_archive_formal_frozen_assets_by_logical_id<P: AsRef<Path>>(
    logical_asset_id: &str,
    root: P,
) -> io::Result<BTreeMap<String, PathBuf>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    for entry in hala_optim_lp_formal_frozen_assets_by_logical_id(logical_asset_id) {
        let path = hala_optim_lp_archive_formal_frozen_asset_entry(entry, root)?;
        written.insert(entry.asset_name.to_string(), path);
    }

    Ok(written)
}

pub fn hala_optim_lp_archive_formal_frozen_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, PathBuf>> {
    let root = root.as_ref();
    let mut written = BTreeMap::new();

    fs::create_dir_all(root)?;
    for entry in hala_optim_lp_formal_frozen_assets() {
        let path = hala_optim_lp_archive_formal_frozen_asset_entry(entry, root)?;
        written.insert(entry.asset_name.to_string(), path);
    }

    Ok(written)
}

pub fn hala_optim_lp_frozen_asset_files() -> &'static [LpFrozenAssetFile] {
    hala_optim_lp_formal_frozen_assets()
}

pub fn hala_optim_lp_frozen_asset_file(name: &str) -> Option<&'static LpFrozenAssetFile> {
    hala_optim_lp_formal_frozen_asset(name)
}

pub fn hala_optim_lp_frozen_asset_by_relative_path(
    relative_path: &str,
) -> Option<&'static LpFrozenAssetFile> {
    hala_optim_lp_formal_frozen_asset_by_relative_path(relative_path)
}

pub fn hala_optim_lp_frozen_asset_json_by_relative_path(
    relative_path: &str,
) -> Option<&'static str> {
    hala_optim_lp_formal_frozen_asset_json_by_relative_path(relative_path)
}

pub fn hala_optim_lp_load_frozen_asset_by_relative_path(
    relative_path: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<Option<String>> {
    hala_optim_lp_load_formal_frozen_asset_by_relative_path(relative_path, asset_root)
}

pub fn hala_optim_lp_frozen_assets_by_logical_id(
    logical_asset_id: &str,
) -> Vec<&'static LpFrozenAssetFile> {
    hala_optim_lp_formal_frozen_assets_by_logical_id(logical_asset_id)
}

pub fn hala_optim_lp_frozen_asset_jsons_by_logical_id(logical_asset_id: &str) -> Vec<&'static str> {
    hala_optim_lp_formal_frozen_asset_jsons_by_logical_id(logical_asset_id)
}

pub fn hala_optim_lp_load_frozen_assets_by_logical_id(
    logical_asset_id: &str,
    asset_root: Option<&Path>,
) -> std::io::Result<Vec<String>> {
    hala_optim_lp_load_formal_frozen_assets_by_logical_id(logical_asset_id, asset_root)
}

pub fn hala_optim_lp_archive_frozen_asset<P: AsRef<Path>>(
    name: &str,
    root: P,
) -> io::Result<Option<PathBuf>> {
    hala_optim_lp_archive_formal_frozen_asset(name, root)
}

pub fn hala_optim_lp_archive_frozen_assets_by_logical_id<P: AsRef<Path>>(
    logical_asset_id: &str,
    root: P,
) -> io::Result<BTreeMap<String, PathBuf>> {
    hala_optim_lp_archive_formal_frozen_assets_by_logical_id(logical_asset_id, root)
}

pub fn hala_optim_lp_archive_frozen_assets<P: AsRef<Path>>(
    root: P,
) -> io::Result<BTreeMap<String, PathBuf>> {
    hala_optim_lp_archive_formal_frozen_assets(root)
}

#[derive(Clone, Debug)]
pub struct LpConstraintMatrixArchive {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub asset_path: &'static str,
    pub storage_kind: &'static str,
    pub n_rows: usize,
    pub n_cols: usize,
    pub nnz: usize,
    pub density: f64,
    pub values: Vec<Vec<f64>>,
    pub row_names: Vec<String>,
    pub column_names: Vec<String>,
    pub row_ptr: Vec<usize>,
    pub col_idx: Vec<usize>,
    pub nonzero_values: Vec<f64>,
}

#[derive(Clone, Debug)]
pub struct LpModelObject {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub asset_path: &'static str,
    pub model_name: String,
    pub objective_sense: &'static str,
    pub objective_offset: f64,
    pub objective: Vec<f64>,
    pub lower_bounds: Vec<f64>,
    pub upper_bounds: Vec<f64>,
    pub constraint_types: Vec<LpConstraintType>,
    pub constraint_lower: Vec<f64>,
    pub constraint_upper: Vec<f64>,
    pub archive: LpConstraintMatrixArchive,
}

#[derive(Clone, Debug)]
pub struct LpBasisRecord {
    pub asset_path: &'static str,
    pub basic_columns: Vec<usize>,
    pub valid: bool,
}

#[derive(Clone, Debug)]
pub struct LpOptimalityReport {
    pub asset_path: &'static str,
    pub primal_objective: f64,
    pub duality_gap: f64,
    pub max_primal_violation: f64,
    pub iterations: usize,
}

#[derive(Clone, Debug)]
pub struct LpResultBundle {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub asset_path: &'static str,
    pub model_name: String,
    pub status: &'static str,
    pub x: Vec<f64>,
    pub objective: f64,
    pub row_activity: Vec<f64>,
    pub workspace_targets: Vec<&'static str>,
    pub basis: LpBasisRecord,
    pub report: LpOptimalityReport,
    pub commitment: LpCommitment,
}

#[derive(Clone, Debug)]
pub struct LpAcceptanceThresholds {
    pub max_primal_violation: f64,
    pub max_objective_error: f64,
    pub max_solution_error: f64,
    pub max_iterations: usize,
}

#[derive(Clone, Debug)]
pub struct LpRegressionSample {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub asset_path: &'static str,
    pub name: &'static str,
    pub scenario: &'static str,
    pub reference_profile: &'static str,
    pub model: LpModelObject,
    pub expected_x: Vec<f64>,
    pub expected_objective: f64,
    pub thresholds: LpAcceptanceThresholds,
}

#[derive(Clone, Debug)]
pub struct LpAcceptanceCaseBundle {
    pub case_id: &'static str,
    pub asset_path: String,
    pub sample: LpRegressionSample,
    pub result: LpResultBundle,
    pub passed: bool,
}

#[derive(Clone, Debug)]
pub struct LpAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: LpGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
    pub evidence_assets: Vec<&'static str>,
}

#[derive(Clone, Debug)]
pub struct LpTemplateAsset {
    pub template_id: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: LpCommitment,
    pub reference_profile: &'static str,
}

#[derive(Clone, Debug)]
pub struct LpStopCriteria {
    pub primal_tol: f64,
    pub dual_tol: f64,
    pub objective_tol: f64,
    pub max_iter: usize,
    pub time_limit_sec: f64,
}

#[derive(Clone, Debug)]
pub struct LpSolverProfile {
    pub requested: &'static str,
    pub resolved: &'static str,
    pub stopping_profile: &'static str,
    pub reason: &'static str,
    pub reference_profile: &'static str,
    pub hardware_track: Vec<&'static str>,
    pub commitment: LpCommitment,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpTemplateModelBlueprint {
    pub problem_class: &'static str,
    pub seed_sample: Option<&'static str>,
    pub editable_sections: Vec<&'static str>,
    pub deliverables: Vec<&'static str>,
    pub linear_object_dependencies: Vec<&'static str>,
    pub research_payload: Vec<&'static str>,
    pub external_bridge_policy: Option<LpExternalBridgePolicy>,
}

#[derive(Clone, Debug)]
pub struct LpTemplateBundle {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub template_id: &'static str,
    pub asset_path: &'static str,
    pub scenario: &'static str,
    pub workflow_id: &'static str,
    pub commitment: LpCommitment,
    pub reference_profile: &'static str,
    pub audience: Vec<&'static str>,
    pub frozen_object_bindings: Vec<&'static str>,
    pub integration_targets: Vec<&'static str>,
    pub default_solver_profile: LpSolverProfile,
    pub default_stop_criteria: LpStopCriteria,
    pub model_blueprint: LpTemplateModelBlueprint,
    pub acceptance_dimensions: Vec<LpGateDimension>,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub asset_path: &'static str,
    pub commitment: LpCommitment,
    pub required_by_workflows: Vec<&'static str>,
    pub integration_targets: Vec<&'static str>,
}

#[derive(Clone, Debug)]
pub struct LpWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: Vec<&'static str>,
    pub outputs: Vec<&'static str>,
    pub entrypoint: &'static str,
    pub output_bindings: BTreeMap<&'static str, &'static str>,
    pub commitment: LpCommitment,
}

#[derive(Clone, Debug)]
pub struct LpWorkspaceRoute {
    pub route_id: &'static str,
    pub display_name: &'static str,
    pub target: &'static str,
    pub package_kinds: Vec<&'static str>,
    pub required_objects: Vec<&'static str>,
    pub commitment: LpCommitment,
    pub project_space_family: &'static str,
    pub scheduler_lane: &'static str,
    pub public: bool,
}

#[derive(Clone, Debug)]
pub struct LpStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
    pub stage: &'static str,
    pub commitment: LpCommitment,
    pub audience: Vec<&'static str>,
}

#[derive(Clone, Debug)]
pub struct LpPromotionRule {
    pub capability_id: &'static str,
    pub current_commitment: LpCommitment,
    pub target_commitment: &'static str,
    pub target_stage: &'static str,
    pub condition: &'static str,
}

#[derive(Clone, Debug)]
pub struct LpCapabilityContract {
    pub capability_id: &'static str,
    pub governance_asset_path: &'static str,
    pub current_stage: &'static str,
    pub current_commitment: LpCommitment,
    pub public: bool,
    pub target_commitment: Option<&'static str>,
    pub target_stage: Option<&'static str>,
    pub promotion_condition: Option<&'static str>,
}

#[derive(Clone, Debug)]
pub struct LpAssetRecord {
    pub asset_id: String,
    pub asset_kind: &'static str,
    pub packet: &'static str,
    pub asset_path: String,
    pub workspace_targets: Vec<&'static str>,
    pub commitment: LpCommitment,
}

#[derive(Clone, Debug)]
pub struct LpFoundationAlignmentEntry {
    pub alignment_id: &'static str,
    pub detail: &'static str,
}

#[derive(Clone, Debug)]
pub struct LpReferenceAlignment {
    pub workflow_reference: &'static str,
    pub capability_thresholds: Vec<&'static str>,
    pub implementation_policy: &'static str,
}

#[derive(Clone, Debug)]
pub struct LpExternalBridgePolicy {
    pub external_bridge_scope: &'static str,
    pub replacement_plan: &'static str,
    pub exit_condition: &'static str,
}

#[derive(Clone, Debug)]
pub struct LpExternalBridgePlan {
    pub bridge_id: &'static str,
    pub active_bridge: &'static str,
    pub scope: Vec<&'static str>,
    pub replacement_stage: &'static str,
    pub replacement_plan: &'static str,
    pub exit_conditions: Vec<&'static str>,
    pub commitment: LpCommitment,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LpDiagnosticSeverity {
    Info,
    Warning,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LpDiagnosticContextEntry {
    pub key: &'static str,
    pub value: String,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LpDiagnosticRecord {
    pub code: &'static str,
    pub severity: LpDiagnosticSeverity,
    pub message: &'static str,
    pub context: Vec<LpDiagnosticContextEntry>,
}

#[derive(Clone, Debug)]
pub struct LpAcceptanceGateResult {
    pub gate_id: &'static str,
    pub dimension: LpGateDimension,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub observed_value: f64,
    pub unit: &'static str,
    pub passed: bool,
    pub evidence_assets: Vec<&'static str>,
}

#[derive(Clone, Debug)]
pub struct LpAcceptanceReport {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub report_id: &'static str,
    pub asset_path: &'static str,
    pub case_ids: Vec<&'static str>,
    pub passed_case_ids: Vec<&'static str>,
    pub failed_case_ids: Vec<&'static str>,
    pub passed: bool,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub workflow_output_coverage_ratio: f64,
    pub workspace_route_coverage_ratio: f64,
    pub max_primal_violation: f64,
    pub max_objective_error: f64,
    pub max_solution_error: f64,
    pub max_runtime_sec: f64,
    pub max_iterations: usize,
    pub gate_results: Vec<LpAcceptanceGateResult>,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpWorkspaceEntry {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub display_name: &'static str,
    pub route_ids: Vec<&'static str>,
    pub integration_targets: Vec<&'static str>,
    pub package_kinds: Vec<&'static str>,
    pub required_objects: Vec<&'static str>,
    pub workflow_ids: Vec<&'static str>,
    pub public_sample_names: Vec<&'static str>,
    pub acceptance_report_id: &'static str,
    pub public: bool,
    pub entry_tags: Vec<&'static str>,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpFoundationPacket {
    pub packet: &'static str,
    pub schema_version: &'static str,
    pub version_tag: &'static str,
    pub stage: &'static str,
    pub asset_path: &'static str,
    pub public_operations: Vec<&'static str>,
    pub public_commitments: Vec<&'static str>,
    pub public_capabilities: Vec<&'static str>,
    pub internal_validation_only: Vec<&'static str>,
    pub internal_validation_capabilities: Vec<&'static str>,
    pub workflow_bindings: Vec<&'static str>,
    pub frozen_objects: Vec<&'static str>,
    pub asset_packets: Vec<&'static str>,
    pub sample_names: Vec<&'static str>,
    pub runtime_alignment: Vec<&'static str>,
    pub integration_targets: Vec<&'static str>,
    pub reference_profiles: Vec<&'static str>,
    pub hardware_evaluation_lanes: Vec<&'static str>,
    pub acceptance_gates: Vec<LpAcceptanceGate>,
    pub template_assets: Vec<LpTemplateAsset>,
    pub stage_deliverables: Vec<LpStageDeliverable>,
    pub promotion_rules: Vec<LpPromotionRule>,
    pub capability_contracts: Vec<LpCapabilityContract>,
    pub acceptance_report_id: &'static str,
    pub acceptance_report_asset_path: &'static str,
    pub workspace_entry_id: &'static str,
    pub workspace_entry_asset_path: &'static str,
    pub workspace_routes: Vec<LpWorkspaceRoute>,
    pub shared_foundation_alignment: Vec<LpFoundationAlignmentEntry>,
    pub reference_alignment: LpReferenceAlignment,
    pub stage_exit_criteria: Vec<&'static str>,
    pub asset_records: Vec<LpAssetRecord>,
    pub external_bridge_policy: LpExternalBridgePolicy,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpFoundationBundle {
    pub foundation_packet: LpFoundationPacket,
    pub formal_objects: Vec<LpFormalObject>,
    pub workflow_contracts: Vec<LpWorkflowContract>,
    pub regression_samples: Vec<LpRegressionSample>,
    pub template_assets: Vec<LpTemplateAsset>,
    pub template_bundles: Vec<LpTemplateBundle>,
    pub stage_deliverables: Vec<LpStageDeliverable>,
    pub promotion_rules: Vec<LpPromotionRule>,
    pub capability_contracts: Vec<LpCapabilityContract>,
    pub workspace_routes: Vec<LpWorkspaceRoute>,
    pub asset_records: Vec<LpAssetRecord>,
    pub acceptance_cases: Vec<LpAcceptanceCaseBundle>,
    pub acceptance_report: LpAcceptanceReport,
    pub workspace_entry: LpWorkspaceEntry,
    pub diagnostics: Vec<LpDiagnosticRecord>,
}

#[derive(Clone, Debug)]
pub struct LpFirstUsableReadinessReport {
    pub report_id: &'static str,
    pub current_stage: &'static str,
    pub target_stage: &'static str,
    pub target_stage_focus: &'static str,
    pub status: &'static str,
    pub acceptance_all_passed: bool,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub workflow_output_coverage_ratio: f64,
    pub workspace_route_coverage_ratio: f64,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_evaluation_lane_count: usize,
    pub native_shadow_case_count: usize,
    pub native_shadow_match_case_count: usize,
    pub native_shadow_match_ratio: f64,
    pub pending_promotion_capability_ids: Vec<&'static str>,
    pub blocking_bridge_ids: Vec<&'static str>,
    pub blocking_reasons: Vec<&'static str>,
    pub diagnostics: Vec<LpDiagnosticRecord>,
    pub version_tag: &'static str,
}

#[derive(Clone, Debug)]
struct SimplexLpResult {
    result: OptimResult,
    basis: Vec<usize>,
}

// ── Nelder-Mead simplex ──

pub fn nelder_mead<F: Fn(&[f64]) -> f64>(
    f: F,
    x0: &[f64],
    tol: f64,
    max_iter: usize,
) -> OptimResult {
    let n = x0.len();
    let mut simplex: Vec<Vec<f64>> = Vec::with_capacity(n + 1);
    simplex.push(x0.to_vec());
    for i in 0..n {
        let mut v = x0.to_vec();
        v[i] += if v[i].abs() > 1e-10 {
            0.05 * v[i]
        } else {
            0.00025
        };
        simplex.push(v);
    }
    let mut fvals: Vec<f64> = simplex.iter().map(|v| f(v)).collect();
    let mut nfev = n + 1;
    let (alpha, gamma, rho, sigma) = (1.0, 2.0, 0.5, 0.5);

    for nit in 0..max_iter {
        let mut order: Vec<usize> = (0..=n).collect();
        order.sort_by(|&a, &b| fvals[a].partial_cmp(&fvals[b]).unwrap());
        let best = order[0];
        let worst = order[n];
        let second_worst = order[n - 1];

        // Check convergence
        let frange = fvals[order[n]] - fvals[order[0]];
        if frange < tol {
            return OptimResult {
                x: simplex[best].clone(),
                fun: fvals[best],
                nit,
                nfev,
                success: true,
            };
        }

        // Centroid (excluding worst)
        let mut centroid = vec![0.0; n];
        for &i in &order[..n] {
            for j in 0..n {
                centroid[j] += simplex[i][j];
            }
        }
        for j in 0..n {
            centroid[j] /= n as f64;
        }

        // Reflection
        let xr: Vec<f64> = (0..n)
            .map(|j| centroid[j] + alpha * (centroid[j] - simplex[worst][j]))
            .collect();
        let fr = f(&xr);
        nfev += 1;

        if fr < fvals[best] {
            // Expansion
            let xe: Vec<f64> = (0..n)
                .map(|j| centroid[j] + gamma * (xr[j] - centroid[j]))
                .collect();
            let fe = f(&xe);
            nfev += 1;
            if fe < fr {
                simplex[worst] = xe;
                fvals[worst] = fe;
            } else {
                simplex[worst] = xr;
                fvals[worst] = fr;
            }
        } else if fr < fvals[second_worst] {
            simplex[worst] = xr;
            fvals[worst] = fr;
        } else {
            // Contraction
            let xc: Vec<f64> = if fr < fvals[worst] {
                (0..n)
                    .map(|j| centroid[j] + rho * (xr[j] - centroid[j]))
                    .collect()
            } else {
                (0..n)
                    .map(|j| centroid[j] + rho * (simplex[worst][j] - centroid[j]))
                    .collect()
            };
            let fc = f(&xc);
            nfev += 1;
            if fc < fvals[worst].min(fr) {
                simplex[worst] = xc;
                fvals[worst] = fc;
            } else {
                // Shrink
                for &i in &order[1..] {
                    for j in 0..n {
                        simplex[i][j] =
                            simplex[best][j] + sigma * (simplex[i][j] - simplex[best][j]);
                    }
                    fvals[i] = f(&simplex[i]);
                    nfev += 1;
                }
            }
        }
    }
    let best = (0..=n)
        .min_by(|&a, &b| fvals[a].partial_cmp(&fvals[b]).unwrap())
        .unwrap();
    OptimResult {
        x: simplex[best].clone(),
        fun: fvals[best],
        nit: max_iter,
        nfev,
        success: false,
    }
}

// ── BFGS ──

pub fn bfgs<F, G>(f: F, grad: G, x0: &[f64], tol: f64, max_iter: usize) -> OptimResult
where
    F: Fn(&[f64]) -> f64,
    G: Fn(&[f64]) -> Vec<f64>,
{
    let n = x0.len();
    let mut x = x0.to_vec();
    let mut fx = f(&x);
    let mut gx = grad(&x);
    let mut nfev = 1;
    let mut h = vec![vec![0.0; n]; n]; // Inverse Hessian approx
    for i in 0..n {
        h[i][i] = 1.0;
    }

    for nit in 0..max_iter {
        let gnorm: f64 = gx.iter().map(|g| g * g).sum::<f64>().sqrt();
        if gnorm < tol {
            return OptimResult {
                x,
                fun: fx,
                nit,
                nfev,
                success: true,
            };
        }
        // Direction: d = -H * g
        let d: Vec<f64> = (0..n)
            .map(|i| -(0..n).map(|j| h[i][j] * gx[j]).sum::<f64>())
            .collect();
        // Line search (backtracking)
        let mut alpha = 1.0;
        let c1 = 1e-4;
        let gdotd: f64 = gx.iter().zip(d.iter()).map(|(g, d)| g * d).sum();
        for _ in 0..40 {
            let x_new: Vec<f64> = (0..n).map(|i| x[i] + alpha * d[i]).collect();
            let fx_new = f(&x_new);
            nfev += 1;
            if fx_new <= fx + c1 * alpha * gdotd {
                break;
            }
            alpha *= 0.5;
        }
        let x_new: Vec<f64> = (0..n).map(|i| x[i] + alpha * d[i]).collect();
        let gx_new = grad(&x_new);
        nfev += 1;
        let s: Vec<f64> = (0..n).map(|i| x_new[i] - x[i]).collect();
        let y: Vec<f64> = (0..n).map(|i| gx_new[i] - gx[i]).collect();
        let sy: f64 = s.iter().zip(y.iter()).map(|(a, b)| a * b).sum();
        if sy > 1e-10 {
            let rho = 1.0 / sy;
            // BFGS update: H = (I - rho*s*y') * H * (I - rho*y*s') + rho*s*s'
            let mut hy = vec![0.0; n];
            for i in 0..n {
                for j in 0..n {
                    hy[i] += h[i][j] * y[j];
                }
            }
            let yhy: f64 = y.iter().zip(hy.iter()).map(|(a, b)| a * b).sum();
            for i in 0..n {
                for j in 0..n {
                    h[i][j] +=
                        rho * ((1.0 + rho * yhy) * s[i] * s[j] - hy[i] * s[j] - s[i] * hy[j]);
                }
            }
        }
        x = x_new;
        fx = f(&x);
        nfev += 1;
        gx = gx_new;
    }
    OptimResult {
        x,
        fun: fx,
        nit: max_iter,
        nfev,
        success: false,
    }
}

// ── Golden section search ──

pub fn golden_section<F: Fn(f64) -> f64>(f: F, mut a: f64, mut b: f64, tol: f64) -> (f64, f64) {
    let gr = (5.0f64.sqrt() - 1.0) / 2.0;
    let mut c = b - gr * (b - a);
    let mut d = a + gr * (b - a);
    let mut fc = f(c);
    let mut fd = f(d);
    while (b - a).abs() > tol {
        if fc < fd {
            b = d;
            d = c;
            fd = fc;
            c = b - gr * (b - a);
            fc = f(c);
        } else {
            a = c;
            c = d;
            fc = fd;
            d = a + gr * (b - a);
            fd = f(d);
        }
    }
    let x = (a + b) / 2.0;
    (x, f(x))
}

// ── Brent's minimization ──

pub fn brent_min<F: Fn(f64) -> f64>(f: F, a: f64, b: f64, tol: f64) -> (f64, f64) {
    let golden = 0.381966011250105;
    let (mut a, mut b) = if a < b { (a, b) } else { (b, a) };
    let mut x = a + golden * (b - a);
    let mut w = x;
    let mut v = x;
    let mut fx = f(x);
    let mut fw = fx;
    let mut fv = fx;
    let mut d: f64 = 0.0;
    let mut e: f64 = 0.0;
    for _ in 0..200 {
        let mid = 0.5 * (a + b);
        let tol1 = tol * x.abs() + 1e-10;
        if (x - mid).abs() <= 2.0 * tol1 - 0.5 * (b - a) {
            return (x, fx);
        }
        let mut use_golden = true;
        if e.abs() > tol1 {
            let r = (x - w) * (fx - fv);
            let q = (x - v) * (fx - fw);
            let p = (x - v) * q - (x - w) * r;
            let q = 2.0 * (q - r);
            let (p, q) = if q > 0.0 { (-p, q) } else { (p, -q) };
            if p.abs() < (0.5 * q * e).abs() && p > q * (a - x) && p < q * (b - x) {
                d = p / q;
                use_golden = false;
            }
        }
        if use_golden {
            e = if x < mid { b - x } else { a - x };
            d = golden * e;
        } else {
            e = d;
        }
        let u = if d.abs() >= tol1 {
            x + d
        } else {
            x + tol1 * d.signum()
        };
        let fu = f(u);
        if fu <= fx {
            if u < x {
                b = x;
            } else {
                a = x;
            }
            v = w;
            fv = fw;
            w = x;
            fw = fx;
            x = u;
            fx = fu;
        } else {
            if u < x {
                a = u;
            } else {
                b = u;
            }
            if fu <= fw || w == x {
                v = w;
                fv = fw;
                w = u;
                fw = fu;
            } else if fu <= fv || v == x || v == w {
                v = u;
                fv = fu;
            }
        }
    }
    (x, fx)
}

// ── Root finding ──

pub fn bisect<F: Fn(f64) -> f64>(
    f: F,
    mut a: f64,
    mut b: f64,
    tol: f64,
) -> Result<f64, &'static str> {
    let mut fa = f(a);
    let mut fb = f(b);
    if fa * fb > 0.0 {
        return Err("f(a) and f(b) must have opposite signs");
    }
    for _ in 0..200 {
        let c = (a + b) / 2.0;
        let fc = f(c);
        if fc.abs() < tol || (b - a) / 2.0 < tol {
            return Ok(c);
        }
        if fa * fc < 0.0 {
            b = c;
            fb = fc;
        } else {
            a = c;
            fa = fc;
        }
    }
    Ok((a + b) / 2.0)
}

pub fn newton_root<F: Fn(f64) -> f64, G: Fn(f64) -> f64>(
    f: F,
    df: G,
    mut x: f64,
    tol: f64,
    max_iter: usize,
) -> Result<f64, &'static str> {
    for _ in 0..max_iter {
        let fx = f(x);
        if fx.abs() < tol {
            return Ok(x);
        }
        let dfx = df(x);
        if dfx.abs() < 1e-15 {
            return Err("Zero derivative");
        }
        x -= fx / dfx;
    }
    Ok(x)
}

pub fn brentq<F: Fn(f64) -> f64>(
    f: F,
    mut a: f64,
    mut b: f64,
    tol: f64,
) -> Result<f64, &'static str> {
    let mut fa = f(a);
    let mut fb = f(b);
    if fa * fb > 0.0 {
        return Err("Same sign at endpoints");
    }
    let mut c = a;
    let mut fc = fa;
    let mut d = b - a;
    let mut e = d;
    for _ in 0..200 {
        if fb * fc > 0.0 {
            c = a;
            fc = fa;
            d = b - a;
            e = d;
        }
        if fc.abs() < fb.abs() {
            a = b;
            b = c;
            c = a;
            fa = fb;
            fb = fc;
            fc = fa;
        }
        let tol1 = 2.0 * f64::EPSILON * b.abs() + 0.5 * tol;
        let m = 0.5 * (c - b);
        if m.abs() <= tol1 || fb == 0.0 {
            return Ok(b);
        }
        if e.abs() >= tol1 && fa.abs() > fb.abs() {
            let s = fb / fa;
            let (p, q) = if a == c {
                (2.0 * m * s, 1.0 - s)
            } else {
                let q = fa / fc;
                let r = fb / fc;
                (
                    (2.0 * m * q * (q - r) - (b - a) * (r - 1.0)) * s,
                    (q - 1.0) * (r - 1.0) * (s - 1.0),
                )
            };
            let (p, q) = if p > 0.0 { (p, -q) } else { (-p, q) };
            if 2.0 * p < (3.0 * m * q - (tol1 * q).abs()).min(e * q) {
                e = d;
                d = p / q;
            } else {
                d = m;
                e = m;
            }
        } else {
            d = m;
            e = m;
        }
        a = b;
        fa = fb;
        b += if d.abs() > tol1 { d } else { tol1 * m.signum() };
        fb = f(b);
    }
    Ok(b)
}

// ── Differential Evolution ──

pub fn differential_evolution<F: Fn(&[f64]) -> f64>(
    f: F,
    bounds: &[(f64, f64)],
    pop_size: usize,
    max_gen: usize,
    cr: f64,
    f_scale: f64,
) -> OptimResult {
    let dim = bounds.len();
    let mut rng_state: u64 = 42;
    let mut rng = || -> f64 {
        rng_state ^= rng_state << 13;
        rng_state ^= rng_state >> 7;
        rng_state ^= rng_state << 17;
        (rng_state >> 11) as f64 / (1u64 << 53) as f64
    };

    let mut pop: Vec<Vec<f64>> = (0..pop_size)
        .map(|_| {
            bounds
                .iter()
                .map(|&(lo, hi)| lo + rng() * (hi - lo))
                .collect()
        })
        .collect();
    let mut fitness: Vec<f64> = pop.iter().map(|x| f(x)).collect();
    let mut nfev = pop_size;

    for _ in 0..max_gen {
        for i in 0..pop_size {
            let (mut a, mut b, mut c) = (i, i, i);
            while a == i {
                a = (rng() * pop_size as f64) as usize % pop_size;
            }
            while b == i || b == a {
                b = (rng() * pop_size as f64) as usize % pop_size;
            }
            while c == i || c == a || c == b {
                c = (rng() * pop_size as f64) as usize % pop_size;
            }
            let j_rand = (rng() * dim as f64) as usize % dim;
            let trial: Vec<f64> = (0..dim)
                .map(|j| {
                    if rng() < cr || j == j_rand {
                        let v = pop[a][j] + f_scale * (pop[b][j] - pop[c][j]);
                        v.max(bounds[j].0).min(bounds[j].1)
                    } else {
                        pop[i][j]
                    }
                })
                .collect();
            let ft = f(&trial);
            nfev += 1;
            if ft <= fitness[i] {
                pop[i] = trial;
                fitness[i] = ft;
            }
        }
    }
    let best = (0..pop_size)
        .min_by(|&a, &b| fitness[a].partial_cmp(&fitness[b]).unwrap())
        .unwrap();
    OptimResult {
        x: pop[best].clone(),
        fun: fitness[best],
        nit: max_gen,
        nfev,
        success: true,
    }
}

// ── Simplex LP ──

fn lp_simplex_with_basis(
    c: &[f64],
    a_ub: &[Vec<f64>],
    b_ub: &[f64],
) -> Result<SimplexLpResult, &'static str> {
    let m = a_ub.len();
    let n = c.len();
    let total = n + m;
    // Tableau: [A | I | b] on top, [c | 0 | 0] on bottom
    let mut tab = vec![vec![0.0; total + 1]; m + 1];
    for i in 0..m {
        for j in 0..n {
            tab[i][j] = a_ub[i][j];
        }
        tab[i][n + i] = 1.0;
        tab[i][total] = b_ub[i];
    }
    for j in 0..n {
        tab[m][j] = c[j];
    }
    let mut basis: Vec<usize> = (n..total).collect();

    let mut nit = 0usize;
    for iter in 0..1000 {
        nit = iter;
        // Find pivot column (most negative in objective row)
        let pivot_col = (0..total)
            .min_by(|&a, &b| tab[m][a].partial_cmp(&tab[m][b]).unwrap())
            .unwrap();
        if tab[m][pivot_col] >= -1e-10 {
            break;
        } // Optimal
          // Find pivot row (minimum ratio test)
        let mut pivot_row = None;
        let mut min_ratio = f64::INFINITY;
        for i in 0..m {
            if tab[i][pivot_col] > 1e-10 {
                let ratio = tab[i][total] / tab[i][pivot_col];
                if ratio < min_ratio {
                    min_ratio = ratio;
                    pivot_row = Some(i);
                }
            }
        }
        let pivot_row = pivot_row.ok_or("Unbounded")?;
        basis[pivot_row] = pivot_col;
        let pivot_val = tab[pivot_row][pivot_col];
        for j in 0..=total {
            tab[pivot_row][j] /= pivot_val;
        }
        for i in 0..=m {
            if i == pivot_row {
                continue;
            }
            let factor = tab[i][pivot_col];
            for j in 0..=total {
                tab[i][j] -= factor * tab[pivot_row][j];
            }
        }
    }
    let mut x = vec![0.0; n];
    for i in 0..m {
        if basis[i] < n {
            x[basis[i]] = tab[i][total];
        }
    }
    let fun = -tab[m][total];
    Ok(SimplexLpResult {
        result: OptimResult {
            x,
            fun,
            nit,
            nfev: 0,
            success: true,
        },
        basis,
    })
}

pub fn linprog(c: &[f64], a_ub: &[Vec<f64>], b_ub: &[f64]) -> Result<OptimResult, &'static str> {
    Ok(lp_simplex_with_basis(c, a_ub, b_ub)?.result)
}

fn lp_archive_density(n_rows: usize, n_cols: usize, nnz: usize) -> f64 {
    let total = n_rows.saturating_mul(n_cols);
    if total == 0 {
        0.0
    } else {
        nnz as f64 / total as f64
    }
}

pub fn lp_constraint_matrix_archive(
    values: &[Vec<f64>],
    row_prefix: &str,
    col_prefix: &str,
) -> LpConstraintMatrixArchive {
    let n_rows = values.len();
    let n_cols = values.first().map(|row| row.len()).unwrap_or(0);
    let nnz = values
        .iter()
        .flatten()
        .filter(|value| value.abs() > 0.0)
        .count();
    LpConstraintMatrixArchive {
        packet: LP_MODEL_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        asset_path: LP_ARCHIVE_ASSET_PATH,
        storage_kind: "dense_row_major",
        n_rows,
        n_cols,
        nnz,
        density: lp_archive_density(n_rows, n_cols, nnz),
        values: values.to_vec(),
        row_names: (0..n_rows)
            .map(|idx| format!("{row_prefix}{idx}"))
            .collect(),
        column_names: (0..n_cols)
            .map(|idx| format!("{col_prefix}{idx}"))
            .collect(),
        row_ptr: Vec::new(),
        col_idx: Vec::new(),
        nonzero_values: Vec::new(),
    }
}

pub fn lp_constraint_matrix_archive_sparse(
    shape: (usize, usize),
    row_ptr: &[usize],
    col_idx: &[usize],
    nonzero_values: &[f64],
    row_names: &[&str],
    column_names: &[&str],
) -> LpConstraintMatrixArchive {
    let (n_rows, n_cols) = shape;
    let mut values = vec![vec![0.0; n_cols]; n_rows];
    let nnz = nonzero_values.len();

    for row in 0..n_rows {
        let start = *row_ptr.get(row).unwrap_or(&0);
        let end = *row_ptr.get(row + 1).unwrap_or(&start);
        for idx in start..end {
            if let (Some(&col), Some(&value)) = (col_idx.get(idx), nonzero_values.get(idx)) {
                if col < n_cols {
                    values[row][col] = value;
                }
            }
        }
    }

    LpConstraintMatrixArchive {
        packet: LP_MODEL_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        asset_path: LP_ARCHIVE_ASSET_PATH,
        storage_kind: "sparse_csr",
        n_rows,
        n_cols,
        nnz,
        density: lp_archive_density(n_rows, n_cols, nnz),
        values,
        row_names: if row_names.len() == n_rows {
            row_names.iter().map(|name| (*name).to_string()).collect()
        } else {
            (0..n_rows).map(|idx| format!("c{idx}")).collect()
        },
        column_names: if column_names.len() == n_cols {
            column_names
                .iter()
                .map(|name| (*name).to_string())
                .collect()
        } else {
            (0..n_cols).map(|idx| format!("x{idx}")).collect()
        },
        row_ptr: row_ptr.to_vec(),
        col_idx: col_idx.to_vec(),
        nonzero_values: nonzero_values.to_vec(),
    }
}

pub fn lp_model_object_with_archive(
    model_name: &str,
    objective: &[f64],
    archive: LpConstraintMatrixArchive,
    constraint_types: &[LpConstraintType],
    constraint_lower: &[f64],
    constraint_upper: &[f64],
    lower_bounds: &[f64],
    upper_bounds: &[f64],
) -> LpModelObject {
    LpModelObject {
        packet: LP_MODEL_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        stage: "foundation_frozen",
        asset_path: LP_MODEL_ASSET_PATH,
        model_name: model_name.to_string(),
        objective_sense: "min",
        objective_offset: 0.0,
        objective: objective.to_vec(),
        lower_bounds: lower_bounds.to_vec(),
        upper_bounds: upper_bounds.to_vec(),
        constraint_types: constraint_types.to_vec(),
        constraint_lower: constraint_lower.to_vec(),
        constraint_upper: constraint_upper.to_vec(),
        archive,
    }
}

pub fn lp_model_object(
    model_name: &str,
    objective: &[f64],
    constraint_matrix: &[Vec<f64>],
    constraint_types: &[LpConstraintType],
    constraint_lower: &[f64],
    constraint_upper: &[f64],
    lower_bounds: &[f64],
    upper_bounds: &[f64],
) -> LpModelObject {
    lp_model_object_with_archive(
        model_name,
        objective,
        lp_constraint_matrix_archive(constraint_matrix, "c", "x"),
        constraint_types,
        constraint_lower,
        constraint_upper,
        lower_bounds,
        upper_bounds,
    )
}

fn lp_row_activity(model: &LpModelObject, x: &[f64]) -> Vec<f64> {
    model
        .archive
        .values
        .iter()
        .map(|row| row.iter().zip(x.iter()).map(|(a, xi)| a * xi).sum::<f64>())
        .collect()
}

fn lp_max_primal_violation(model: &LpModelObject, activity: &[f64]) -> f64 {
    let mut max_violation: f64 = 0.0;
    for i in 0..activity.len() {
        let value = activity[i];
        let lo = model.constraint_lower[i];
        let hi = model.constraint_upper[i];
        let violation = match model.constraint_types[i] {
            LpConstraintType::Eq => (value - lo).abs(),
            LpConstraintType::Le => (value - hi).max(0.0),
            LpConstraintType::Ge => (lo - value).max(0.0),
            LpConstraintType::Range => (lo - value).max((value - hi).max(0.0)),
        };
        max_violation = max_violation.max(violation);
    }
    max_violation
}

fn lp_objective_value(model: &LpModelObject, x: &[f64]) -> f64 {
    model.objective_offset
        + model
            .objective
            .iter()
            .zip(x.iter())
            .map(|(c, xi)| c * xi)
            .sum::<f64>()
}

#[derive(Clone, Debug)]
struct LpLinearConstraintRow {
    coeffs: Vec<f64>,
    rhs: f64,
}

#[derive(Clone, Debug)]
struct LpVertexSolveResult {
    x: Vec<f64>,
    basic_columns: Vec<usize>,
    iterations: usize,
}

fn lp_dot(lhs: &[f64], rhs: &[f64]) -> f64 {
    lhs.iter().zip(rhs.iter()).map(|(a, b)| a * b).sum()
}

fn lp_shifted_rhs(coeffs: &[f64], shift: &[f64], rhs: f64) -> f64 {
    rhs - lp_dot(coeffs, shift)
}

fn lp_constraint_activity(coeffs: &[f64], x: &[f64]) -> f64 {
    coeffs.iter().zip(x.iter()).map(|(a, xi)| a * xi).sum()
}

fn lp_solve_square_system(matrix: &[Vec<f64>], rhs: &[f64]) -> Option<Vec<f64>> {
    let n = rhs.len();
    let mut a = matrix.to_vec();
    let mut b = rhs.to_vec();

    if a.len() != n || a.iter().any(|row| row.len() != n) {
        return None;
    }

    for col in 0..n {
        let pivot_row = (col..n)
            .max_by(|&lhs, &rhs_idx| {
                a[lhs][col]
                    .abs()
                    .partial_cmp(&a[rhs_idx][col].abs())
                    .unwrap()
            })
            .unwrap();
        if a[pivot_row][col].abs() <= 1.0e-10 {
            return None;
        }
        if pivot_row != col {
            a.swap(col, pivot_row);
            b.swap(col, pivot_row);
        }

        let pivot = a[col][col];
        for j in col..n {
            a[col][j] /= pivot;
        }
        b[col] /= pivot;

        for row in 0..n {
            if row == col {
                continue;
            }
            let factor = a[row][col];
            if factor.abs() <= 1.0e-12 {
                continue;
            }
            for j in col..n {
                a[row][j] -= factor * a[col][j];
            }
            b[row] -= factor * b[col];
        }
    }

    Some(b)
}

fn lp_visit_combinations<F>(
    total: usize,
    choose: usize,
    start: usize,
    current: &mut Vec<usize>,
    visit: &mut F,
) where
    F: FnMut(&[usize]),
{
    if current.len() == choose {
        visit(current);
        return;
    }

    if choose > total || start >= total {
        return;
    }

    let remaining_needed = choose - current.len();
    if remaining_needed > total - start {
        return;
    }

    for idx in start..=total - remaining_needed {
        current.push(idx);
        lp_visit_combinations(total, choose, idx + 1, current, visit);
        current.pop();
    }
}

fn lp_shifted_constraint_rows(
    model: &LpModelObject,
) -> Result<
    (
        Vec<f64>,
        Vec<LpLinearConstraintRow>,
        Vec<LpLinearConstraintRow>,
    ),
    &'static str,
> {
    let n = model.objective.len();
    let mut shift = Vec::with_capacity(n);
    let mut equalities = Vec::new();
    let mut inequalities = Vec::new();

    for &lower in &model.lower_bounds {
        if !lower.is_finite() {
            return Err("LP foundation vertex solver requires finite lower bounds");
        }
        shift.push(lower);
    }

    for i in 0..model.archive.n_rows {
        let coeffs = model.archive.values[i].clone();
        let shifted_lower = lp_shifted_rhs(&coeffs, &shift, model.constraint_lower[i]);
        let shifted_upper = lp_shifted_rhs(&coeffs, &shift, model.constraint_upper[i]);

        match model.constraint_types[i] {
            LpConstraintType::Le => inequalities.push(LpLinearConstraintRow {
                coeffs,
                rhs: shifted_upper,
            }),
            LpConstraintType::Ge => inequalities.push(LpLinearConstraintRow {
                coeffs: coeffs.iter().map(|value| -*value).collect(),
                rhs: -shifted_lower,
            }),
            LpConstraintType::Eq => equalities.push(LpLinearConstraintRow {
                coeffs,
                rhs: shifted_lower,
            }),
            LpConstraintType::Range => {
                inequalities.push(LpLinearConstraintRow {
                    coeffs: coeffs.clone(),
                    rhs: shifted_upper,
                });
                inequalities.push(LpLinearConstraintRow {
                    coeffs: coeffs.iter().map(|value| -*value).collect(),
                    rhs: -shifted_lower,
                });
            }
        }
    }

    for j in 0..n {
        if model.upper_bounds[j].is_finite() {
            let mut coeffs = vec![0.0; n];
            coeffs[j] = 1.0;
            inequalities.push(LpLinearConstraintRow {
                coeffs,
                rhs: model.upper_bounds[j] - shift[j],
            });
        }

        let mut coeffs = vec![0.0; n];
        coeffs[j] = -1.0;
        inequalities.push(LpLinearConstraintRow { coeffs, rhs: 0.0 });
    }

    Ok((shift, equalities, inequalities))
}

fn lp_candidate_feasible(
    equalities: &[LpLinearConstraintRow],
    inequalities: &[LpLinearConstraintRow],
    y: &[f64],
) -> bool {
    let eq_ok = equalities
        .iter()
        .all(|row| (lp_constraint_activity(&row.coeffs, y) - row.rhs).abs() <= 1.0e-8);
    let ineq_ok = inequalities
        .iter()
        .all(|row| lp_constraint_activity(&row.coeffs, y) <= row.rhs + 1.0e-8);
    eq_ok && ineq_ok
}

fn lp_vertex_solve(model: &LpModelObject) -> Result<LpVertexSolveResult, &'static str> {
    let n = model.objective.len();
    if n == 0 {
        return Ok(LpVertexSolveResult {
            x: Vec::new(),
            basic_columns: Vec::new(),
            iterations: 0,
        });
    }

    let (shift, equalities, inequalities) = lp_shifted_constraint_rows(model)?;
    if equalities.len() > n {
        return Err("too many equality constraints for LP foundation vertex solver");
    }

    let active_ineq_needed = n.saturating_sub(equalities.len());
    if active_ineq_needed > inequalities.len() {
        return Err("LP foundation vertex solver could not form a bounded active set");
    }

    let mut best_x: Option<Vec<f64>> = None;
    let mut best_basic_columns = Vec::new();
    let mut best_objective = 0.0;
    let mut iterations = 0usize;
    let mut found = false;

    let mut visit = |active_indices: &[usize]| {
        let mut matrix = Vec::with_capacity(n);
        let mut rhs = Vec::with_capacity(n);

        for row in &equalities {
            matrix.push(row.coeffs.clone());
            rhs.push(row.rhs);
        }
        for &ineq_index in active_indices {
            let row = &inequalities[ineq_index];
            matrix.push(row.coeffs.clone());
            rhs.push(row.rhs);
        }

        if matrix.len() != n {
            return;
        }

        iterations += 1;
        let Some(y) = lp_solve_square_system(&matrix, &rhs) else {
            return;
        };
        if !lp_candidate_feasible(&equalities, &inequalities, &y) {
            return;
        }

        let x: Vec<f64> = y
            .iter()
            .zip(shift.iter())
            .map(|(value, lower)| value + lower)
            .collect();
        let objective = lp_objective_value(model, &x);
        let prefer_candidate = if !found {
            true
        } else if model.objective_sense == "max" {
            objective > best_objective + 1.0e-10
        } else {
            objective < best_objective - 1.0e-10
        };

        if prefer_candidate {
            found = true;
            best_objective = objective;
            best_basic_columns = x
                .iter()
                .enumerate()
                .filter_map(|(index, value)| (*value > 1.0e-8).then_some(index))
                .collect();
            best_x = Some(x);
        }
    };

    if active_ineq_needed == 0 {
        visit(&[]);
    } else {
        lp_visit_combinations(
            inequalities.len(),
            active_ineq_needed,
            0,
            &mut Vec::new(),
            &mut visit,
        );
    }

    let x = best_x.ok_or("LP foundation vertex solver could not find a feasible vertex")?;
    Ok(LpVertexSolveResult {
        x,
        basic_columns: best_basic_columns,
        iterations,
    })
}

pub fn lp_solve_bundle(model: &LpModelObject) -> Result<LpResultBundle, &'static str> {
    let solved = lp_vertex_solve(model)?;
    let x = solved.x.clone();
    let objective = lp_objective_value(model, &x);
    let row_activity = lp_row_activity(model, &x);
    let max_primal_violation = lp_max_primal_violation(model, &row_activity);

    Ok(LpResultBundle {
        packet: LP_RESULT_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        stage: "foundation_frozen",
        asset_path: LP_RESULT_ASSET_PATH,
        model_name: model.model_name.clone(),
        status: "HALA_OPTIM_CONVERGED",
        x,
        objective,
        row_activity,
        workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
        basis: LpBasisRecord {
            asset_path: LP_BASIS_ASSET_PATH,
            basic_columns: solved.basic_columns,
            valid: true,
        },
        report: LpOptimalityReport {
            asset_path: LP_OPTIMALITY_ASSET_PATH,
            primal_objective: objective,
            duality_gap: 0.0,
            max_primal_violation,
            iterations: solved.iterations,
        },
        commitment: LpCommitment::Public,
    })
}

pub fn lp_acceptance_gate(result: &LpResultBundle, sample: &LpRegressionSample) -> bool {
    let objective_error = (result.objective - sample.expected_objective).abs();
    let solution_error = result
        .x
        .iter()
        .zip(sample.expected_x.iter())
        .map(|(lhs, rhs)| (lhs - rhs).abs())
        .fold(0.0f64, f64::max);
    result.report.max_primal_violation <= sample.thresholds.max_primal_violation
        && objective_error <= sample.thresholds.max_objective_error
        && solution_error <= sample.thresholds.max_solution_error
        && result.report.iterations <= sample.thresholds.max_iterations
}

pub fn lp_regression_samples() -> Vec<LpRegressionSample> {
    let thresholds = lp_acceptance_thresholds_default();

    let teaching = lp_model_object(
        "lp_teaching_sample",
        &[-3.0, -2.0],
        &[vec![1.0, 1.0], vec![1.0, 0.0], vec![0.0, 1.0]],
        &[
            LpConstraintType::Le,
            LpConstraintType::Le,
            LpConstraintType::Le,
        ],
        &[-f64::INFINITY, -f64::INFINITY, -f64::INFINITY],
        &[4.0, 2.0, 3.0],
        &[0.0, 0.0],
        &[f64::INFINITY, f64::INFINITY],
    );
    let dense = lp_model_object(
        "lp_dense_regression_sample",
        &[2.0, 1.0, 3.0],
        &[vec![1.0, 1.0, 1.0], vec![1.0, 2.0, 0.0]],
        &[LpConstraintType::Eq, LpConstraintType::Ge],
        &[4.0, 2.0],
        &[4.0, f64::INFINITY],
        &[0.0, 0.0, 0.0],
        &[f64::INFINITY, f64::INFINITY, f64::INFINITY],
    );
    let sparse_load = lp_model_object_with_archive(
        "lp_sparse_load_regression_sample",
        &[2.0, 1.0, 3.0],
        lp_constraint_matrix_archive_sparse(
            (2, 3),
            &[0, 3, 5],
            &[0, 1, 2, 0, 1],
            &[1.0, 1.0, 1.0, 1.0, 2.0],
            &["mass_balance", "coverage"],
            &["x0", "x1", "x2"],
        ),
        &[LpConstraintType::Eq, LpConstraintType::Ge],
        &[4.0, 2.0],
        &[4.0, f64::INFINITY],
        &[0.0, 0.0, 0.0],
        &[f64::INFINITY, f64::INFINITY, f64::INFINITY],
    );
    let factory_mix = lp_model_object(
        "lp_factory_mix_regression_sample",
        &[-7.0, -5.0],
        &[vec![1.0, 1.0], vec![2.0, 1.0], vec![1.0, 0.0]],
        &[
            LpConstraintType::Le,
            LpConstraintType::Le,
            LpConstraintType::Le,
        ],
        &[-f64::INFINITY, -f64::INFINITY, -f64::INFINITY],
        &[6.0, 8.0, 4.0],
        &[0.0, 0.0],
        &[f64::INFINITY, f64::INFINITY],
    );
    vec![
        LpRegressionSample {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: "foundation_frozen",
            asset_path: "industrial_case_and_regression_sample_bundle/lp_teaching_sample",
            name: "lp_teaching_sample",
            scenario: "linear programming teaching sample",
            reference_profile: "matlab_optimization_toolbox_workflow_reference",
            model: teaching,
            expected_x: vec![2.0, 2.0],
            expected_objective: -10.0,
            thresholds: thresholds.clone(),
        },
        LpRegressionSample {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: "foundation_frozen",
            asset_path: "industrial_case_and_regression_sample_bundle/lp_dense_regression_sample",
            name: "lp_dense_regression_sample",
            scenario: "dense regression sample for LP smoke checks",
            reference_profile: "gurobi_capability_threshold",
            model: dense,
            expected_x: vec![0.0, 4.0, 0.0],
            expected_objective: 4.0,
            thresholds: thresholds.clone(),
        },
        LpRegressionSample {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: "foundation_frozen",
            asset_path:
                "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample",
            name: "lp_sparse_load_regression_sample",
            scenario: "sparse archive regression sample for model-loading and formal object reuse",
            reference_profile: "matlab_optimization_toolbox_workflow_reference",
            model: sparse_load,
            expected_x: vec![0.0, 4.0, 0.0],
            expected_objective: 4.0,
            thresholds: thresholds.clone(),
        },
        LpRegressionSample {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: "foundation_frozen",
            asset_path:
                "industrial_case_and_regression_sample_bundle/lp_factory_mix_regression_sample",
            name: "lp_factory_mix_regression_sample",
            scenario: "industrial LP factory mix regression sample",
            reference_profile: "cplex_result_interpretation_threshold",
            model: factory_mix,
            expected_x: vec![2.0, 4.0],
            expected_objective: -34.0,
            thresholds: thresholds.clone(),
        },
    ]
}

fn lp_acceptance_case_errors(case: &LpAcceptanceCaseBundle) -> (f64, f64) {
    let objective_error = (case.result.objective - case.sample.expected_objective).abs();
    let solution_error = case
        .result
        .x
        .iter()
        .zip(case.sample.expected_x.iter())
        .map(|(lhs, rhs)| (lhs - rhs).abs())
        .fold(0.0f64, f64::max);
    (objective_error, solution_error)
}

fn lp_acceptance_gate_passed(comparator: &str, observed: f64, threshold: f64) -> bool {
    match comparator {
        ">=" => observed + 1.0e-12 >= threshold,
        "<=" => observed <= threshold + 1.0e-12,
        "==" => (observed - threshold).abs() <= 1.0e-12,
        _ => false,
    }
}

fn lp_case_materializes_workflow_output(case: &LpAcceptanceCaseBundle, output_id: &str) -> bool {
    match output_id {
        "lp_model_object" => case.sample.model.asset_path == LP_MODEL_ASSET_PATH,
        "constraint_matrix_archive" => {
            case.sample.model.archive.asset_path == LP_ARCHIVE_ASSET_PATH
        }
        "basis_record" => case.result.basis.asset_path == LP_BASIS_ASSET_PATH,
        "optimality_report" => case.result.report.asset_path == LP_OPTIMALITY_ASSET_PATH,
        "result_object_bundle" => {
            case.result.packet == LP_RESULT_PACKET && case.result.asset_path == LP_RESULT_ASSET_PATH
        }
        "solve_log_cache_bundle" => {
            let solve_log_relative_path = format!("{}/solve_log.json", case.sample.asset_path);
            hala_optim_lp_formal_frozen_asset_by_relative_path(&solve_log_relative_path)
                .map(|asset| {
                    asset.packet == LP_LOG_PACKET
                        && asset.logical_asset_id == "solve_log_cache_bundle"
                })
                .unwrap_or(false)
        }
        _ => false,
    }
}

fn lp_public_workflow_entrypoint_exists(entrypoint: &str) -> bool {
    matches!(
        entrypoint,
        "hala_lp_model_object_create" | "hala_lp_run_workflow"
    )
}

fn lp_workflow_output_failures(
    workflow_contracts: &[LpWorkflowContract],
    formal_objects: &[LpFormalObject],
    cases: &[LpAcceptanceCaseBundle],
) -> BTreeMap<&'static str, Vec<(&'static str, Vec<&'static str>)>> {
    let formal_object_ids: HashSet<&'static str> = formal_objects
        .iter()
        .map(|object| object.object_id)
        .collect();
    let mut failures = BTreeMap::new();

    for workflow in workflow_contracts {
        let mut case_failures = Vec::new();
        for case in cases {
            let mut reasons = Vec::new();
            if !lp_public_workflow_entrypoint_exists(workflow.entrypoint) {
                reasons.push("missing_entrypoint");
            }
            if workflow.outputs.len() != workflow.output_bindings.len() {
                reasons.push("output_binding_mismatch");
            }
            for output_id in &workflow.outputs {
                if !workflow.output_bindings.contains_key(output_id) {
                    reasons.push("missing_output_binding");
                }
                if !formal_object_ids.contains(output_id) {
                    reasons.push("missing_formal_object");
                    continue;
                }
                if !lp_case_materializes_workflow_output(case, output_id) {
                    reasons.push("missing_output_materialization");
                }
            }
            for output_id in workflow.output_bindings.keys() {
                if !workflow.outputs.contains(output_id) {
                    reasons.push("undeclared_output_binding");
                }
            }
            reasons.sort_unstable();
            reasons.dedup();
            if !reasons.is_empty() {
                case_failures.push((case.case_id, reasons));
            }
        }
        if !case_failures.is_empty() {
            failures.insert(workflow.workflow_id, case_failures);
        }
    }

    failures
}

fn lp_workflow_output_coverage_ratio(
    workflow_contracts: &[LpWorkflowContract],
    workflow_output_failures: &BTreeMap<&'static str, Vec<(&'static str, Vec<&'static str>)>>,
) -> f64 {
    if workflow_contracts.is_empty() {
        return 0.0;
    }

    (workflow_contracts.len() - workflow_output_failures.len()) as f64
        / workflow_contracts.len() as f64
}

fn lp_format_workflow_output_failures(
    workflow_output_failures: &BTreeMap<&'static str, Vec<(&'static str, Vec<&'static str>)>>,
) -> String {
    workflow_output_failures
        .iter()
        .map(|(workflow_id, case_failures)| {
            let case_summary = case_failures
                .iter()
                .map(|(case_id, reasons)| format!("{}:{}", case_id, reasons.join("|")))
                .collect::<Vec<_>>()
                .join(";");
            format!("{}=[{}]", workflow_id, case_summary)
        })
        .collect::<Vec<_>>()
        .join(",")
}

fn lp_acceptance_report_diagnostics(
    workflow_contracts: &[LpWorkflowContract],
    workflow_coverage_ratio: f64,
    workflow_output_coverage_ratio: f64,
    workflow_output_failures: &BTreeMap<&'static str, Vec<(&'static str, Vec<&'static str>)>>,
    workspace_route_coverage_ratio: f64,
    gate_results: &[LpAcceptanceGateResult],
) -> Vec<LpDiagnosticRecord> {
    let mut diagnostics = Vec::new();

    if workflow_coverage_ratio < 1.0 {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_WORKFLOW_COVERAGE",
            LpDiagnosticSeverity::Warning,
            "LP formal object catalog does not cover every required public workflow contract",
            vec![
                ("observed_ratio", workflow_coverage_ratio.to_string()),
                (
                    "workflow_ids",
                    format!(
                        "[{}]",
                        workflow_contracts
                            .iter()
                            .map(|workflow| workflow.workflow_id)
                            .collect::<Vec<_>>()
                            .join(", ")
                    ),
                ),
            ],
        ));
    }
    if workflow_output_coverage_ratio < 1.0 {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_WORKFLOW_OUTPUT_COVERAGE",
            LpDiagnosticSeverity::Warning,
            "LP public workflow contracts do not fully resolve their declared outputs through the frozen executable entrypoints",
            vec![
                ("observed_ratio", workflow_output_coverage_ratio.to_string()),
                (
                    "workflow_output_failures",
                    lp_format_workflow_output_failures(workflow_output_failures),
                ),
            ],
        ));
    }
    if workspace_route_coverage_ratio < 1.0 {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_WORKSPACE_ROUTE_COVERAGE",
            LpDiagnosticSeverity::Warning,
            "LP whole-machine workspace routes do not cover every required target",
            vec![
                ("observed_ratio", workspace_route_coverage_ratio.to_string()),
                (
                    "required_targets",
                    format!("[{}]", LP_WORKSPACE_TARGETS.join(", ")),
                ),
            ],
        ));
    }
    diagnostics.extend(gate_results.iter().filter(|gate| !gate.passed).map(|gate| {
        lp_diagnostic(
            "HALA_LP_ACCEPTANCE_GATE_FAILED",
            LpDiagnosticSeverity::Warning,
            "LP foundation acceptance gate failed",
            vec![
                ("gate_id", gate.gate_id.to_string()),
                ("metric_id", gate.metric_id.to_string()),
                ("observed_value", gate.observed_value.to_string()),
                ("threshold", gate.threshold.to_string()),
            ],
        )
    }));

    diagnostics
}

fn lp_workspace_entry_diagnostics(
    routes: &[LpWorkspaceRoute],
    workflows: &[LpWorkflowContract],
    acceptance_report: &LpAcceptanceReport,
) -> Vec<LpDiagnosticRecord> {
    let route_ids: Vec<&'static str> = routes.iter().map(|route| route.route_id).collect();
    let workflow_ids: Vec<&'static str> = workflows
        .iter()
        .map(|workflow| workflow.workflow_id)
        .collect();
    let workflow_entrypoints: Vec<&'static str> = workflows
        .iter()
        .map(|workflow| workflow.entrypoint)
        .collect();
    let mut diagnostics = vec![
        lp_diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_READY",
            LpDiagnosticSeverity::Info,
            "LP workspace entry is ready for desktop shell, task scheduler, and project-space integration",
            vec![
                ("entry_id", LP_WORKSPACE_ENTRY_ID.to_string()),
                ("route_ids", format!("[{}]", route_ids.join(", "))),
            ],
        ),
        lp_diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_WORKFLOWS",
            LpDiagnosticSeverity::Info,
            "LP workspace entry is bound to executable public workflow contracts and their frozen output projections",
            vec![
                ("workflow_ids", format!("[{}]", workflow_ids.join(", "))),
                ("entrypoints", format!("[{}]", workflow_entrypoints.join(", "))),
            ],
        ),
    ];
    if !acceptance_report.failed_case_ids.is_empty() {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_BLOCKED",
            LpDiagnosticSeverity::Warning,
            "LP workspace entry carries failing acceptance cases",
            vec![(
                "failed_case_ids",
                format!("[{}]", acceptance_report.failed_case_ids.join(", ")),
            )],
        ));
    }
    if acceptance_report.workflow_output_coverage_ratio < 1.0 {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_WORKSPACE_ENTRY_CONTRACT_DRIFT",
            LpDiagnosticSeverity::Warning,
            "LP workspace entry is carrying public workflow contracts whose declared outputs are not fully materialized by the frozen execution path",
            vec![(
                "workflow_output_coverage_ratio",
                acceptance_report.workflow_output_coverage_ratio.to_string(),
            )],
        ));
    }

    diagnostics
}

fn lp_extract_json_string_field(contents: &str, field: &str) -> Option<String> {
    let needle = format!("\"{}\": ", field);
    let start = contents.find(&needle)? + needle.len();
    let remainder = contents.get(start..)?.strip_prefix('"')?;
    let end = remainder.find('"')?;
    Some(remainder[..end].replace("\\\"", "\"").replace("\\\\", "\\"))
}

fn lp_native_shadow_validation_summary(
    cases: &[LpAcceptanceCaseBundle],
) -> (usize, usize, Option<String>) {
    let mut native_case_count = 0usize;
    let mut native_match_count = 0usize;
    let mut native_bridge_reason = None;

    for case in cases {
        let result_relative_path = format!("{}/result.json", case.sample.asset_path);
        let Some(result_json) =
            hala_optim_lp_formal_frozen_asset_json_by_relative_path(&result_relative_path)
        else {
            continue;
        };

        // Keep the Rust asset surface aligned with the frozen result diagnostics
        // without introducing a second JSON parsing stack for this metadata-only gate.
        if result_json.contains("\"code\": \"HALA_LP_NATIVE_PUBLIC_MAINLINE\"") {
            native_case_count += 1;
            native_match_count += 1;
        } else if result_json.contains("\"code\": \"HALA_LP_NATIVE_SHADOW_MATCH\"") {
            native_case_count += 1;
            native_match_count += 1;
        } else if result_json.contains("\"code\": \"HALA_LP_NATIVE_SHADOW_MISMATCH\"") {
            native_case_count += 1;
        } else if result_json.contains("\"code\": \"HALA_LP_NATIVE_SHADOW_UNAVAILABLE\"")
            && native_bridge_reason.is_none()
        {
            native_bridge_reason = lp_extract_json_string_field(result_json, "reason");
        }
    }

    (native_case_count, native_match_count, native_bridge_reason)
}

fn lp_acceptance_thresholds_default() -> LpAcceptanceThresholds {
    LpAcceptanceThresholds {
        max_primal_violation: 1e-7,
        max_objective_error: 1e-8,
        max_solution_error: 1e-7,
        max_iterations: 2000,
    }
}

pub fn lp_workflow_contracts() -> Vec<LpWorkflowContract> {
    vec![
        LpWorkflowContract {
            workflow_id: "optimization_object_modeling_and_constraint_boundary_confirmation",
            display_name: "Optimization Object Modeling and Constraint Boundary Confirmation",
            required_objects: vec!["lp_model_object", "constraint_matrix_archive"],
            outputs: vec!["lp_model_object", "constraint_matrix_archive"],
            entrypoint: "hala_lp_model_object_create",
            output_bindings: BTreeMap::from([
                ("lp_model_object", "model"),
                ("constraint_matrix_archive", "model.constraint_archive"),
            ]),
            commitment: LpCommitment::Public,
        },
        LpWorkflowContract {
            workflow_id: "problem_data_preparation_and_model_loading",
            display_name: "Problem Data Preparation and Model Loading",
            required_objects: vec![
                "lp_model_object",
                "constraint_matrix_archive",
                "solve_log_cache_bundle",
            ],
            outputs: vec![
                "lp_model_object",
                "constraint_matrix_archive",
                "solve_log_cache_bundle",
            ],
            entrypoint: "hala_lp_run_workflow",
            output_bindings: BTreeMap::from([
                ("lp_model_object", "result_bundle.model"),
                (
                    "constraint_matrix_archive",
                    "result_bundle.model.constraint_archive",
                ),
                ("solve_log_cache_bundle", "log_bundle"),
            ]),
            commitment: LpCommitment::Public,
        },
        LpWorkflowContract {
            workflow_id: "solver_selection_and_stopping_criteria_configuration",
            display_name: "Solver Selection and Stopping Criteria Configuration",
            required_objects: vec![
                "lp_model_object",
                "constraint_matrix_archive",
                "solve_log_cache_bundle",
                "basis_record",
                "optimality_report",
                "result_object_bundle",
            ],
            outputs: vec![
                "basis_record",
                "optimality_report",
                "result_object_bundle",
                "solve_log_cache_bundle",
            ],
            entrypoint: "hala_lp_run_workflow",
            output_bindings: BTreeMap::from([
                ("basis_record", "result_bundle.basis_record"),
                ("optimality_report", "result_bundle.optimality_report"),
                ("result_object_bundle", "result_bundle"),
                ("solve_log_cache_bundle", "log_bundle"),
            ]),
            commitment: LpCommitment::Public,
        },
    ]
}

pub fn lp_formal_objects() -> Vec<LpFormalObject> {
    let workflow_ids: Vec<&'static str> = lp_workflow_contracts()
        .iter()
        .map(|contract| contract.workflow_id)
        .collect();
    vec![
        LpFormalObject {
            object_id: "lp_model_object",
            display_name: "LP Model Object",
            asset_path: LP_MODEL_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: workflow_ids.clone(),
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "constraint_matrix_archive",
            display_name: "Constraint Matrix Archive",
            asset_path: LP_ARCHIVE_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: workflow_ids.clone(),
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "basis_record",
            display_name: "Basis Record",
            asset_path: LP_BASIS_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: vec!["solver_selection_and_stopping_criteria_configuration"],
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "optimality_report",
            display_name: "Optimality Report",
            asset_path: LP_OPTIMALITY_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: vec!["solver_selection_and_stopping_criteria_configuration"],
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "result_object_bundle",
            display_name: "Result Object Bundle",
            asset_path: LP_RESULT_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: workflow_ids.clone(),
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "solve_log_cache_bundle",
            display_name: "Solve Log Cache Bundle",
            asset_path: LP_LOG_ASSET_PATH,
            commitment: LpCommitment::Public,
            required_by_workflows: vec![
                "problem_data_preparation_and_model_loading",
                "solver_selection_and_stopping_criteria_configuration",
            ],
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
        LpFormalObject {
            object_id: "regression_sample_bundle",
            display_name: "Regression Sample Bundle",
            asset_path: LP_SAMPLE_ASSET_ROOT,
            commitment: LpCommitment::Public,
            required_by_workflows: workflow_ids,
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        },
    ]
}

pub fn lp_acceptance_gates() -> Vec<LpAcceptanceGate> {
    let thresholds = lp_acceptance_thresholds_default();
    vec![
        LpAcceptanceGate {
            gate_id: "lp_functional_completeness_gate",
            dimension: LpGateDimension::FunctionalCompleteness,
            metric_id: "formal_object_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec![LP_FOUNDATION_ASSET_PATH, LP_ASSET_CATALOG_PATH],
        },
        LpAcceptanceGate {
            gate_id: "lp_workflow_contract_gate",
            dimension: LpGateDimension::FunctionalCompleteness,
            metric_id: "workflow_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec![LP_FORMAL_OBJECTS_ASSET_PATH, LP_WORKFLOWS_ASSET_PATH],
        },
        LpAcceptanceGate {
            gate_id: "lp_workflow_output_gate",
            dimension: LpGateDimension::FunctionalCompleteness,
            metric_id: "workflow_output_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec![
                LP_WORKFLOWS_ASSET_PATH,
                LP_RESULT_ASSET_PATH,
                LP_LOG_ASSET_PATH,
            ],
        },
        LpAcceptanceGate {
            gate_id: "lp_workspace_route_gate",
            dimension: LpGateDimension::FunctionalCompleteness,
            metric_id: "workspace_route_coverage_ratio",
            comparator: ">=",
            threshold: 1.0,
            unit: "ratio",
            evidence_assets: vec![
                LP_WORKSPACE_ROUTES_ASSET_PATH,
                LP_WORKSPACE_ENTRY_ASSET_PATH,
            ],
        },
        LpAcceptanceGate {
            gate_id: "lp_numerical_stability_gate",
            dimension: LpGateDimension::NumericalStability,
            metric_id: "max_primal_violation",
            comparator: "<=",
            threshold: thresholds.max_primal_violation,
            unit: "residual",
            evidence_assets: vec![LP_OPTIMALITY_ASSET_PATH, LP_SAMPLE_ASSET_ROOT],
        },
        LpAcceptanceGate {
            gate_id: "lp_performance_ceiling_gate",
            dimension: LpGateDimension::PerformanceCeiling,
            metric_id: "max_iterations",
            comparator: "<=",
            threshold: thresholds.max_iterations as f64,
            unit: "iterations",
            evidence_assets: vec![LP_LOG_ASSET_PATH, LP_SAMPLE_ASSET_ROOT],
        },
    ]
}

pub fn lp_template_assets() -> Vec<LpTemplateAsset> {
    vec![
        LpTemplateAsset {
            template_id: "lp_teaching_template",
            scenario: "linear programming teaching sample",
            workflow_id: "optimization_object_modeling_and_constraint_boundary_confirmation",
            asset_path: "industrial_case_and_regression_sample_bundle/templates/lp_teaching_template",
            commitment: LpCommitment::Public,
            reference_profile: "matlab_optimization_toolbox_workflow_reference",
        },
        LpTemplateAsset {
            template_id: "qp_research_reproduction_template",
            scenario: "quadratic programming research reproduction experiment",
            workflow_id: "solver_selection_and_stopping_criteria_configuration",
            asset_path: "industrial_case_and_regression_sample_bundle/templates/qp_research_reproduction_template",
            commitment: LpCommitment::InternalValidation,
            reference_profile: "gurobi_capability_threshold",
        },
    ]
}

fn lp_template_acceptance_dimensions() -> Vec<LpGateDimension> {
    vec![
        LpGateDimension::FunctionalCompleteness,
        LpGateDimension::NumericalStability,
        LpGateDimension::PerformanceCeiling,
    ]
}

fn lp_default_stop_criteria() -> LpStopCriteria {
    LpStopCriteria {
        primal_tol: 1.0e-8,
        dual_tol: 1.0e-8,
        objective_tol: 1.0e-10,
        max_iter: 2000,
        time_limit_sec: 0.0,
    }
}

fn lp_template_solver_profile(
    requested: &'static str,
    resolved: &'static str,
    reason: &'static str,
    reference_profile: &'static str,
    commitment: LpCommitment,
    diagnostics: Vec<LpDiagnosticRecord>,
) -> LpSolverProfile {
    LpSolverProfile {
        requested,
        resolved,
        stopping_profile: "simplex_tolerances",
        reason,
        reference_profile,
        hardware_track: LP_HARDWARE_EVALUATION_LANES.to_vec(),
        commitment,
        diagnostics,
    }
}

pub fn lp_template_bundles() -> Vec<LpTemplateBundle> {
    let teaching_stop = lp_default_stop_criteria();
    let qp_stop = LpStopCriteria {
        max_iter: 4000,
        objective_tol: 1.0e-9,
        time_limit_sec: 120.0,
        ..teaching_stop.clone()
    };

    vec![
        LpTemplateBundle {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            template_id: "lp_teaching_template",
            asset_path: "industrial_case_and_regression_sample_bundle/templates/lp_teaching_template",
            scenario: "linear programming teaching sample",
            workflow_id: "optimization_object_modeling_and_constraint_boundary_confirmation",
            commitment: LpCommitment::Public,
            reference_profile: "matlab_optimization_toolbox_workflow_reference",
            audience: LP_AUDIENCE.to_vec(),
            frozen_object_bindings: vec![
                "lp_model_object",
                "constraint_matrix_archive",
                "basis_record",
                "optimality_report",
            ],
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
            default_solver_profile: lp_template_solver_profile(
                "dual-simplex",
                "dual-simplex",
                "foundation-frozen public path uses a self-developed simplex core",
                "matlab_optimization_toolbox_workflow_reference",
                LpCommitment::Public,
                Vec::new(),
            ),
            default_stop_criteria: teaching_stop,
            model_blueprint: LpTemplateModelBlueprint {
                problem_class: "linear_programming",
                seed_sample: Some("lp_teaching_sample"),
                editable_sections: vec![
                    "objective",
                    "constraint_matrix_archive",
                    "constraint_bounds",
                    "variable_bounds",
                ],
                deliverables: vec![
                    "lp_model_object",
                    "constraint_matrix_archive",
                    "result_object_bundle",
                    "solve_log_cache_bundle",
                ],
                linear_object_dependencies: Vec::new(),
                research_payload: Vec::new(),
                external_bridge_policy: None,
            },
            acceptance_dimensions: lp_template_acceptance_dimensions(),
            diagnostics: vec![lp_diagnostic(
                "HALA_LP_TEMPLATE_PUBLIC",
                LpDiagnosticSeverity::Info,
                "LP teaching template is a public mainline asset for object modeling and boundary confirmation",
                vec![("template_id", "lp_teaching_template".to_string())],
            )],
        },
        LpTemplateBundle {
            packet: LP_SAMPLE_PACKET,
            schema_version: "lp.freeze.v1",
            version_tag: LP_VERSION_TAG,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            template_id: "qp_research_reproduction_template",
            asset_path:
                "industrial_case_and_regression_sample_bundle/templates/qp_research_reproduction_template",
            scenario: "quadratic programming research reproduction experiment",
            workflow_id: "solver_selection_and_stopping_criteria_configuration",
            commitment: LpCommitment::InternalValidation,
            reference_profile: "gurobi_capability_threshold",
            audience: LP_AUDIENCE.to_vec(),
            frozen_object_bindings: vec![
                "lp_model_object",
                "constraint_matrix_archive",
                "basis_record",
                "optimality_report",
            ],
            integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
            default_solver_profile: lp_template_solver_profile(
                "interior-point",
                "interior-point",
                "requested profile remains internal-validation only during the foundation-frozen stage",
                "gurobi_capability_threshold",
                LpCommitment::InternalValidation,
                vec![lp_diagnostic(
                    "HALA_LP_PROFILE_INTERNAL_ONLY",
                    LpDiagnosticSeverity::Info,
                    "requested LP profile is retained for internal validation and is routed to the frozen simplex core",
                    vec![("requested", "interior-point".to_string())],
                )],
            ),
            default_stop_criteria: qp_stop,
            model_blueprint: LpTemplateModelBlueprint {
                problem_class: "quadratic_programming",
                seed_sample: None,
                editable_sections: Vec::new(),
                deliverables: Vec::new(),
                linear_object_dependencies: vec!["lp_model_object", "constraint_matrix_archive"],
                research_payload: vec![
                    "quadratic_hessian",
                    "linear_constraints",
                    "stopping_criteria",
                    "result_interpretation",
                ],
                external_bridge_policy: Some(lp_external_bridge_policy()),
            },
            acceptance_dimensions: lp_template_acceptance_dimensions(),
            diagnostics: vec![lp_diagnostic(
                "HALA_LP_TEMPLATE_INTERNAL",
                LpDiagnosticSeverity::Info,
                "QP research reproduction template remains in internal-validation mode until the first usable capability stage",
                vec![(
                    "template_id",
                    "qp_research_reproduction_template".to_string(),
                )],
            )],
        },
    ]
}

pub fn lp_workspace_routes() -> Vec<LpWorkspaceRoute> {
    vec![
        LpWorkspaceRoute {
            route_id: "hala.optim.lp.desktop_workspace_entry",
            display_name: "LP Desktop Workspace Entry",
            target: "desktop_shell.workspace",
            package_kinds: LP_WORKSPACE_PACKAGE_KINDS.to_vec(),
            required_objects: LP_WORKSPACE_REQUIRED_OBJECTS.to_vec(),
            commitment: LpCommitment::Public,
            project_space_family: "hala_optim",
            scheduler_lane: "hala.optim.lp.foundation",
            public: true,
        },
        LpWorkspaceRoute {
            route_id: "hala.optim.lp.task_scheduler_entry",
            display_name: "LP Task Scheduler Entry",
            target: "task_scheduler",
            package_kinds: LP_WORKSPACE_PACKAGE_KINDS.to_vec(),
            required_objects: LP_WORKSPACE_REQUIRED_OBJECTS.to_vec(),
            commitment: LpCommitment::Public,
            project_space_family: "hala_optim",
            scheduler_lane: "hala.optim.lp.foundation",
            public: true,
        },
        LpWorkspaceRoute {
            route_id: "hala.optim.lp.project_space_entry",
            display_name: "LP Project Space Entry",
            target: "project_space",
            package_kinds: LP_WORKSPACE_PACKAGE_KINDS.to_vec(),
            required_objects: LP_WORKSPACE_REQUIRED_OBJECTS.to_vec(),
            commitment: LpCommitment::Public,
            project_space_family: "hala_optim",
            scheduler_lane: "hala.optim.lp.foundation",
            public: true,
        },
    ]
}

pub fn lp_stage_deliverables() -> Vec<LpStageDeliverable> {
    vec![
        LpStageDeliverable {
            deliverable_id: "foundation_formal_lp_objects",
            category: "function",
            asset_path: LP_RESULT_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_acceptance_report",
            category: "acceptance",
            asset_path: LP_ACCEPTANCE_REPORT_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_diagnostic_contract",
            category: "diagnostics",
            asset_path: LP_LOG_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_workflow_contracts",
            category: "workflow_contracts",
            asset_path: LP_WORKFLOWS_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_reference_documentation",
            category: "documentation",
            asset_path: LP_FOUNDATION_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_template_assets",
            category: "templates",
            asset_path: LP_TEMPLATE_BUNDLES_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_public_samples",
            category: "public_samples",
            asset_path: LP_SAMPLE_ASSET_ROOT,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_workspace_routes",
            category: "integration",
            asset_path: LP_WORKSPACE_ROUTES_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
        LpStageDeliverable {
            deliverable_id: "foundation_lp_workspace_entry",
            category: "workspace_entry",
            asset_path: LP_WORKSPACE_ENTRY_ASSET_PATH,
            stage: LP_STAGE_FOUNDATION_FROZEN,
            commitment: LpCommitment::Public,
            audience: LP_AUDIENCE.to_vec(),
        },
    ]
}

pub fn lp_promotion_rules() -> Vec<LpPromotionRule> {
    vec![
        LpPromotionRule {
            capability_id: LP_CAPABILITY_FROZEN_OBJECTS,
            current_commitment: LpCommitment::Public,
            target_commitment: LP_TARGET_FIRST_USABLE_MAINLINE,
            target_stage: LP_STAGE_FIRST_USABLE,
            condition: "lp_model_object, constraint_matrix_archive, basis_record, and optimality_report stay schema-stable and pass all three acceptance dimensions inside desktop shell workspace, task scheduler, and project space",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_RESULT_AND_LOG_ASSET_PACKS,
            current_commitment: LpCommitment::Public,
            target_commitment: LP_TARGET_FIRST_USABLE_MAINLINE,
            target_stage: LP_STAGE_FIRST_USABLE,
            condition: "optimization_result_object_pack, model_and_solve_log_cache_bundle, and industrial_case_and_regression_sample_bundle are reused directly by public workflows without temporary scripts or private cache semantics",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_REVISED_SIMPLEX,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PUBLIC_MAINLINE,
            target_stage: LP_STAGE_FIRST_USABLE,
            condition: "the revised-simplex path uses the frozen LP objects, shared runtime diagnostics, and self-developed solver code while matching public acceptance samples and stopping-criteria contracts",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_INTERIOR_POINT,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PUBLIC_MAINLINE,
            target_stage: LP_STAGE_CROSS_MODULE,
            condition: "the interior-point path completes LP and QP workflow handoff through frozen result objects, shared diagnostics, and self-developed solver assets without external bridge dependency",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_QP_RESEARCH_TEMPLATE,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PUBLIC_MAINLINE,
            target_stage: LP_STAGE_CROSS_MODULE,
            condition: "the QP research reproduction template runs through frozen LP object carriers, formal stop-criteria configuration, and self-developed QP or LP result interpretation before public promotion",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_AVX2_BATCH,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PERFORMANCE_PROMOTED,
            target_stage: LP_STAGE_PERFORMANCE_CLOSURE,
            condition: "avx2 small LP and QP batch routing shows user-visible end-to-end latency reduction while preserving frozen object semantics and shared error-model behavior",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_AVX512_BATCH,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PERFORMANCE_PROMOTED,
            target_stage: LP_STAGE_PERFORMANCE_CLOSURE,
            condition: "avx512 dense-constraint and gradient batches improve supported-hardware throughput without splitting diagnostics, result interpretation, or regression evidence assets",
        },
        LpPromotionRule {
            capability_id: LP_CAPABILITY_CUDA_SUBPROBLEM,
            current_commitment: LpCommitment::InternalValidation,
            target_commitment: LP_TARGET_PERFORMANCE_PROMOTED,
            target_stage: LP_STAGE_PERFORMANCE_CLOSURE,
            condition: "cuda subproblem parallelism and large-scale heuristics reduce user wait time while the public workflow continues to round-trip through frozen LP result and log bundles",
        },
    ]
}

fn lp_diagnostic(
    code: &'static str,
    severity: LpDiagnosticSeverity,
    message: &'static str,
    context: Vec<(&'static str, String)>,
) -> LpDiagnosticRecord {
    LpDiagnosticRecord {
        code,
        severity,
        message,
        context: context
            .into_iter()
            .map(|(key, value)| LpDiagnosticContextEntry { key, value })
            .collect(),
    }
}

fn lp_external_bridge_policy() -> LpExternalBridgePolicy {
    LpExternalBridgePolicy {
        external_bridge_scope: LP_EXTERNAL_BRIDGE_SCOPE,
        replacement_plan: LP_EXTERNAL_BRIDGE_REPLACEMENT_PLAN,
        exit_condition: LP_EXTERNAL_BRIDGE_EXIT_CONDITION,
    }
}

pub fn lp_external_bridge_plan() -> LpExternalBridgePlan {
    let policy = lp_external_bridge_policy();
    let active_bridge = policy.external_bridge_scope.trim();
    let mut scope = Vec::new();
    if !active_bridge.is_empty() {
        scope.push(active_bridge);
        scope.extend(LP_REFERENCE_PROFILES);
        scope.push("native_shadow_validation");
    }

    let diagnostics = if scope.is_empty() {
        vec![
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_SCOPE",
                LpDiagnosticSeverity::Info,
                "LP first-usable promotion no longer carries active external bridge scope",
                vec![
                    ("active_bridge", active_bridge.to_string()),
                    ("scope", scope.join(",")),
                ],
            ),
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT",
                LpDiagnosticSeverity::Info,
                "LP revised-simplex public path is served by self-developed native solver assets",
                vec![("replacement_plan", policy.replacement_plan.to_string())],
            ),
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_EXIT",
                LpDiagnosticSeverity::Info,
                "LP external bridge exit conditions are satisfied for the promoted revised-simplex public path",
                vec![("exit_condition", policy.exit_condition.to_string())],
            ),
        ]
    } else {
        vec![
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_SCOPE",
                LpDiagnosticSeverity::Warning,
                "LP first-usable promotion still carries internal-validation bridge scope for reference-profile alignment and native shadow validation",
                vec![
                    ("active_bridge", active_bridge.to_string()),
                    ("scope", scope.join(",")),
                ],
            ),
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT",
                LpDiagnosticSeverity::Info,
                "LP first-usable promotion requires replacing the remaining bridge scope with self-developed public solver assets",
                vec![("replacement_plan", policy.replacement_plan.to_string())],
            ),
            lp_diagnostic(
                "HALA_LP_EXTERNAL_BRIDGE_EXIT",
                LpDiagnosticSeverity::Info,
                "LP external bridge scope must exit before first usable capability promotion completes",
                vec![("exit_condition", policy.exit_condition.to_string())],
            ),
        ]
    };

    LpExternalBridgePlan {
        bridge_id: LP_CAPABILITY_EXTERNAL_BRIDGE,
        active_bridge,
        scope,
        replacement_stage: LP_STAGE_FIRST_USABLE,
        replacement_plan: policy.replacement_plan,
        exit_conditions: vec![
            policy.exit_condition,
            "revised_simplex_profile_promoted_to_public_mainline",
            "public_lp_workflows_no_longer_depend_on_shadow_validation_only_paths",
        ],
        commitment: if active_bridge.is_empty() {
            LpCommitment::Public
        } else {
            LpCommitment::InternalValidation
        },
        diagnostics,
    }
}

fn lp_capability_governance_asset_path(capability_id: &str) -> &'static str {
    match capability_id {
        "formal_lp_model_object" => LP_MODEL_ASSET_PATH,
        "formal_constraint_matrix_archive" => LP_ARCHIVE_ASSET_PATH,
        "formal_basis_record" => LP_BASIS_ASSET_PATH,
        "formal_optimality_report" => LP_OPTIMALITY_ASSET_PATH,
        "workflow_optimization_object_modeling_and_constraint_boundary_confirmation"
        | "workflow_problem_data_preparation_and_model_loading"
        | "workflow_solver_selection_and_stopping_criteria_configuration" => {
            LP_WORKFLOWS_ASSET_PATH
        }
        "public_linear_programming_teaching_template" => LP_TEMPLATE_BUNDLES_ASSET_PATH,
        "public_lp_regression_sample_bundle" => LP_SAMPLE_ASSET_ROOT,
        "lp_acceptance_report" => LP_ACCEPTANCE_REPORT_ASSET_PATH,
        "lp_workspace_entry" => LP_WORKSPACE_ENTRY_ASSET_PATH,
        "foundation_stage_deliverables" => LP_STAGE_DELIVERABLES_ASSET_PATH,
        "lp_workspace_entry_routes" => LP_WORKSPACE_ROUTES_ASSET_PATH,
        LP_CAPABILITY_EXTERNAL_BRIDGE => LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH,
        "matlab_optimization_toolbox_workflow_reference"
        | "gurobi_capability_threshold"
        | "cplex_result_interpretation_threshold" => LP_FOUNDATION_ASSET_PATH,
        _ => LP_PROMOTION_RULES_ASSET_PATH,
    }
}

fn lp_capability_current_commitment(
    capability_id: &str,
    promotion_rule: Option<&LpPromotionRule>,
) -> LpCommitment {
    if LP_PUBLIC_CAPABILITIES.contains(&capability_id) {
        return LpCommitment::Public;
    }
    if LP_INTERNAL_VALIDATION_CAPABILITIES.contains(&capability_id) {
        return LpCommitment::InternalValidation;
    }
    if let Some(rule) = promotion_rule {
        if rule.current_commitment == LpCommitment::InternalValidation {
            return LpCommitment::InternalValidation;
        }
    }
    LpCommitment::Public
}

pub fn lp_capability_contracts() -> Vec<LpCapabilityContract> {
    let promotion_rules = lp_promotion_rules();
    let bridge_plan = lp_external_bridge_plan();
    let mut seen = HashSet::new();
    let mut capability_ids = Vec::new();

    for capability_id in LP_PUBLIC_CAPABILITIES {
        if seen.insert(capability_id) {
            capability_ids.push(capability_id);
        }
    }
    for capability_id in LP_INTERNAL_VALIDATION_CAPABILITIES {
        if seen.insert(capability_id) {
            capability_ids.push(capability_id);
        }
    }
    for rule in &promotion_rules {
        if seen.insert(rule.capability_id) {
            capability_ids.push(rule.capability_id);
        }
    }

    capability_ids
        .into_iter()
        .map(|capability_id| {
            let promotion_rule = promotion_rules
                .iter()
                .find(|rule| rule.capability_id == capability_id);
            let current_commitment =
                lp_capability_current_commitment(capability_id, promotion_rule);
            let mut target_commitment = promotion_rule.map(|rule| rule.target_commitment);
            let mut target_stage = promotion_rule.map(|rule| rule.target_stage);
            let mut promotion_condition = promotion_rule.map(|rule| rule.condition);

            if capability_id == LP_CAPABILITY_EXTERNAL_BRIDGE {
                target_commitment = Some(LP_TARGET_PUBLIC_MAINLINE);
                target_stage = Some(bridge_plan.replacement_stage);
                promotion_condition = bridge_plan.exit_conditions.first().copied();
            }

            LpCapabilityContract {
                capability_id,
                governance_asset_path: lp_capability_governance_asset_path(capability_id),
                current_stage: LP_STAGE_FOUNDATION_FROZEN,
                current_commitment,
                public: current_commitment == LpCommitment::Public,
                target_commitment,
                target_stage,
                promotion_condition,
            }
        })
        .collect()
}

pub fn lp_asset_records() -> Vec<LpAssetRecord> {
    let mut records = vec![
        LpAssetRecord {
            asset_id: "foundation_packet".to_string(),
            asset_kind: "foundation_packet",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_FOUNDATION_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "formal_objects".to_string(),
            asset_kind: "formal_object_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_FORMAL_OBJECTS_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "workflow_contracts".to_string(),
            asset_kind: "workflow_contract_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_WORKFLOWS_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "acceptance_gates".to_string(),
            asset_kind: "acceptance_gate_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_ACCEPTANCE_GATES_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "acceptance_report".to_string(),
            asset_kind: "acceptance_report",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_ACCEPTANCE_REPORT_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "template_assets".to_string(),
            asset_kind: "template_asset_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_TEMPLATE_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "template_bundles".to_string(),
            asset_kind: "template_bundle_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_TEMPLATE_BUNDLES_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "stage_deliverables".to_string(),
            asset_kind: "stage_deliverable_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_STAGE_DELIVERABLES_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "promotion_rules".to_string(),
            asset_kind: "capability_promotion_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_PROMOTION_RULES_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "capability_contracts".to_string(),
            asset_kind: "capability_contract_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_CAPABILITY_CONTRACTS_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "external_bridge_plan".to_string(),
            asset_kind: "external_bridge_plan",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_EXTERNAL_BRIDGE_PLAN_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::InternalValidation,
        },
        LpAssetRecord {
            asset_id: "first_usable_readiness_report".to_string(),
            asset_kind: "stage_readiness_report",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_FIRST_USABLE_READINESS_REPORT_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::InternalValidation,
        },
        LpAssetRecord {
            asset_id: "workspace_routes".to_string(),
            asset_kind: "workspace_route_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_WORKSPACE_ROUTES_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "workspace_entry".to_string(),
            asset_kind: "workspace_entry",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_WORKSPACE_ENTRY_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "asset_catalog".to_string(),
            asset_kind: "asset_catalog",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_ASSET_CATALOG_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
        LpAssetRecord {
            asset_id: "foundation_bundle".to_string(),
            asset_kind: "foundation_bundle",
            packet: LP_FOUNDATION_PACKET,
            asset_path: LP_FOUNDATION_BUNDLE_ASSET_PATH.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        },
    ];

    for template in lp_template_assets() {
        records.push(LpAssetRecord {
            asset_id: template.template_id.to_string(),
            asset_kind: "template_bundle",
            packet: LP_SAMPLE_PACKET,
            asset_path: template.asset_path.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: template.commitment,
        });
    }

    for sample in lp_regression_samples() {
        records.push(LpAssetRecord {
            asset_id: sample.name.to_string(),
            asset_kind: "regression_sample_bundle",
            packet: sample.packet,
            asset_path: sample.asset_path.to_string(),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        });
        records.push(LpAssetRecord {
            asset_id: format!("{}_acceptance_case_bundle", sample.name),
            asset_kind: "acceptance_case_bundle",
            packet: LP_SAMPLE_PACKET,
            asset_path: format!("{}/{}", LP_ACCEPTANCE_CASE_ASSET_ROOT, sample.name),
            workspace_targets: LP_WORKSPACE_TARGETS.to_vec(),
            commitment: LpCommitment::Public,
        });
    }

    records
}

pub fn lp_acceptance_cases() -> Vec<LpAcceptanceCaseBundle> {
    lp_regression_samples()
        .into_iter()
        .map(|sample| {
            let result = lp_solve_bundle(&sample.model).unwrap();
            let passed = lp_acceptance_gate(&result, &sample);
            LpAcceptanceCaseBundle {
                case_id: sample.name,
                asset_path: format!("{}/{}", LP_ACCEPTANCE_CASE_ASSET_ROOT, sample.name),
                sample,
                result,
                passed,
            }
        })
        .collect()
}

pub fn lp_acceptance_report() -> LpAcceptanceReport {
    let cases = lp_acceptance_cases();
    let formal_objects = lp_formal_objects();
    let workflow_contracts = lp_workflow_contracts();
    let workspace_routes = lp_workspace_routes();
    let gates = lp_acceptance_gates();

    let frozen_ids: HashSet<&'static str> = [
        "lp_model_object",
        "constraint_matrix_archive",
        "basis_record",
        "optimality_report",
    ]
    .into_iter()
    .collect();
    let formal_object_ids: HashSet<&'static str> =
        formal_objects.iter().map(|item| item.object_id).collect();
    let formal_object_coverage_ratio = if frozen_ids.is_empty() {
        0.0
    } else {
        formal_objects
            .iter()
            .filter(|item| frozen_ids.contains(item.object_id))
            .count() as f64
            / frozen_ids.len() as f64
    };
    let workflow_coverage_ratio = if workflow_contracts.is_empty() {
        0.0
    } else {
        workflow_contracts
            .iter()
            .filter(|workflow| {
                workflow
                    .required_objects
                    .iter()
                    .all(|object_id| formal_object_ids.contains(*object_id))
            })
            .count() as f64
            / workflow_contracts.len() as f64
    };
    let workflow_output_failures =
        lp_workflow_output_failures(&workflow_contracts, &formal_objects, &cases);
    let workflow_output_coverage_ratio =
        lp_workflow_output_coverage_ratio(&workflow_contracts, &workflow_output_failures);
    let public_route_targets: HashSet<&'static str> = workspace_routes
        .iter()
        .filter(|route| route.public)
        .map(|route| route.target)
        .collect();
    let workspace_route_coverage_ratio = if LP_WORKSPACE_TARGETS.is_empty() {
        0.0
    } else {
        public_route_targets.len() as f64 / LP_WORKSPACE_TARGETS.len() as f64
    };

    let case_ids: Vec<&'static str> = cases.iter().map(|case| case.case_id).collect();
    let passed_case_ids: Vec<&'static str> = cases
        .iter()
        .filter(|case| case.passed)
        .map(|case| case.case_id)
        .collect();
    let failed_case_ids: Vec<&'static str> = cases
        .iter()
        .filter(|case| !case.passed)
        .map(|case| case.case_id)
        .collect();
    let max_primal_violation = cases
        .iter()
        .map(|case| case.result.report.max_primal_violation)
        .fold(0.0f64, f64::max);
    let (max_objective_error, max_solution_error) =
        cases.iter().fold((0.0f64, 0.0f64), |acc, case| {
            let (objective_error, solution_error) = lp_acceptance_case_errors(case);
            (acc.0.max(objective_error), acc.1.max(solution_error))
        });
    let max_iterations = cases
        .iter()
        .map(|case| case.result.report.iterations)
        .max()
        .unwrap_or(0);

    let gate_results: Vec<LpAcceptanceGateResult> = gates
        .into_iter()
        .map(|gate| {
            let observed_value = match gate.metric_id {
                "formal_object_coverage_ratio" => formal_object_coverage_ratio,
                "workflow_coverage_ratio" => workflow_coverage_ratio,
                "workflow_output_coverage_ratio" => workflow_output_coverage_ratio,
                "workspace_route_coverage_ratio" => workspace_route_coverage_ratio,
                "max_primal_violation" => max_primal_violation,
                "max_iterations" => max_iterations as f64,
                _ => 0.0,
            };
            let passed = lp_acceptance_gate_passed(gate.comparator, observed_value, gate.threshold);
            LpAcceptanceGateResult {
                gate_id: gate.gate_id,
                dimension: gate.dimension,
                metric_id: gate.metric_id,
                comparator: gate.comparator,
                threshold: gate.threshold,
                observed_value,
                unit: gate.unit,
                passed,
                evidence_assets: gate.evidence_assets.clone(),
            }
        })
        .collect();
    let passed = failed_case_ids.is_empty() && gate_results.iter().all(|item| item.passed);
    let diagnostics = lp_acceptance_report_diagnostics(
        &workflow_contracts,
        workflow_coverage_ratio,
        workflow_output_coverage_ratio,
        &workflow_output_failures,
        workspace_route_coverage_ratio,
        &gate_results,
    );

    LpAcceptanceReport {
        packet: LP_FOUNDATION_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        stage: LP_STAGE_FOUNDATION_FROZEN,
        report_id: LP_ACCEPTANCE_REPORT_ID,
        asset_path: LP_ACCEPTANCE_REPORT_ASSET_PATH,
        case_ids,
        passed_case_ids,
        failed_case_ids,
        passed,
        formal_object_coverage_ratio,
        workflow_coverage_ratio,
        workflow_output_coverage_ratio,
        workspace_route_coverage_ratio,
        max_primal_violation,
        max_objective_error,
        max_solution_error,
        max_runtime_sec: 0.0,
        max_iterations,
        gate_results,
        diagnostics,
    }
}

pub fn lp_workspace_entry() -> LpWorkspaceEntry {
    let routes = lp_workspace_routes();
    let workflows = lp_workflow_contracts();
    let samples = lp_regression_samples();
    let acceptance_report = lp_acceptance_report();
    let route_ids: Vec<&'static str> = routes.iter().map(|route| route.route_id).collect();
    let workflow_ids: Vec<&'static str> = workflows
        .iter()
        .map(|workflow| workflow.workflow_id)
        .collect();
    let public_sample_names: Vec<&'static str> = samples.iter().map(|sample| sample.name).collect();
    let diagnostics = lp_workspace_entry_diagnostics(&routes, &workflows, &acceptance_report);
    LpWorkspaceEntry {
        packet: LP_FOUNDATION_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        stage: LP_STAGE_FOUNDATION_FROZEN,
        entry_id: LP_WORKSPACE_ENTRY_ID,
        asset_path: LP_WORKSPACE_ENTRY_ASSET_PATH,
        display_name: "LP Foundation Workspace Entry",
        route_ids,
        integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        package_kinds: LP_WORKSPACE_PACKAGE_KINDS.to_vec(),
        required_objects: LP_WORKSPACE_REQUIRED_OBJECTS.to_vec(),
        workflow_ids,
        public_sample_names,
        acceptance_report_id: LP_ACCEPTANCE_REPORT_ID,
        public: true,
        entry_tags: vec!["workspace_entry_ready", "foundation_frozen", "lp"],
        diagnostics,
    }
}

pub fn lp_foundation_packet() -> LpFoundationPacket {
    let samples = lp_regression_samples();
    let formal_objects = lp_formal_objects();
    let workflow_contracts = lp_workflow_contracts();
    let acceptance_gates = lp_acceptance_gates();
    let acceptance_report = lp_acceptance_report();
    let template_assets = lp_template_assets();
    let stage_deliverables = lp_stage_deliverables();
    let promotion_rules = lp_promotion_rules();
    let capability_contracts = lp_capability_contracts();
    let workspace_routes = lp_workspace_routes();
    let asset_records = lp_asset_records();
    let workspace_entry = lp_workspace_entry();
    let diagnostics = vec![
        lp_diagnostic(
            "HALA_LP_INTERNAL_PATHS",
            LpDiagnosticSeverity::Info,
            "revised-simplex, interior-point, qp research template and hardware acceleration tracks stay in internal-validation mode during the foundation-frozen stage",
            vec![(
                "internal_only",
                format!("[{}]", LP_INTERNAL_VALIDATION_CAPABILITIES.join(", ")),
            )],
        ),
        lp_diagnostic(
            "HALA_LP_RUNTIME_ALIGNMENT",
            LpDiagnosticSeverity::Info,
            "LP frozen objects align with the shared runtime error model, diagnostic tags, object pool, tensor-sparse containers and numeric core",
            vec![(
                "alignment",
                format!("[{}]", LP_RUNTIME_ALIGNMENT.join(", ")),
            )],
        ),
        lp_diagnostic(
            "HALA_LP_STAGE_DELIVERABLES",
            LpDiagnosticSeverity::Info,
            "LP foundation delivery covers function, performance, diagnostics, documentation, templates, public samples, and integration routes",
            vec![
                ("deliverable_count", stage_deliverables.len().to_string()),
                ("workspace_entry_id", LP_WORKSPACE_ENTRY_ID.to_string()),
            ],
        ),
        lp_diagnostic(
            "HALA_LP_ACCEPTANCE_REPORT_READY",
            LpDiagnosticSeverity::Info,
            "LP foundation acceptance report is frozen as a formal asset",
            vec![
                ("report_id", acceptance_report.report_id.to_string()),
                (
                    "failed_case_count",
                    acceptance_report.failed_case_ids.len().to_string(),
                ),
            ],
        ),
    ];
    LpFoundationPacket {
        packet: LP_FOUNDATION_PACKET,
        schema_version: "lp.freeze.v1",
        version_tag: LP_VERSION_TAG,
        stage: LP_STAGE_FOUNDATION_FROZEN,
        asset_path: LP_FOUNDATION_ASSET_PATH,
        public_operations: LP_PUBLIC_OPERATIONS.to_vec(),
        public_commitments: formal_objects.iter().map(|item| item.object_id).collect(),
        public_capabilities: LP_PUBLIC_CAPABILITIES.to_vec(),
        internal_validation_only: LP_INTERNAL_VALIDATION_ONLY.to_vec(),
        internal_validation_capabilities: LP_INTERNAL_VALIDATION_CAPABILITIES.to_vec(),
        workflow_bindings: workflow_contracts
            .iter()
            .map(|contract| contract.workflow_id)
            .collect(),
        frozen_objects: vec![
            "lp_model_object",
            "constraint_matrix_archive",
            "basis_record",
            "optimality_report",
        ],
        asset_packets: vec![
            LP_MODEL_PACKET,
            LP_RESULT_PACKET,
            LP_LOG_PACKET,
            LP_SAMPLE_PACKET,
        ],
        sample_names: samples.iter().map(|sample| sample.name).collect(),
        runtime_alignment: LP_RUNTIME_ALIGNMENT.to_vec(),
        integration_targets: LP_WORKSPACE_TARGETS.to_vec(),
        reference_profiles: LP_REFERENCE_PROFILES.to_vec(),
        hardware_evaluation_lanes: LP_HARDWARE_EVALUATION_LANES.to_vec(),
        acceptance_gates,
        template_assets,
        stage_deliverables,
        promotion_rules,
        capability_contracts,
        acceptance_report_id: acceptance_report.report_id,
        acceptance_report_asset_path: acceptance_report.asset_path,
        workspace_entry_id: LP_WORKSPACE_ENTRY_ID,
        workspace_entry_asset_path: workspace_entry.asset_path,
        workspace_routes,
        shared_foundation_alignment: LP_SHARED_FOUNDATION_ALIGNMENT
            .into_iter()
            .map(|(alignment_id, detail)| LpFoundationAlignmentEntry {
                alignment_id,
                detail,
            })
            .collect(),
        reference_alignment: LpReferenceAlignment {
            workflow_reference: LP_REFERENCE_ALIGNMENT_WORKFLOW_REFERENCE,
            capability_thresholds: LP_REFERENCE_ALIGNMENT_CAPABILITY_THRESHOLDS.to_vec(),
            implementation_policy: LP_REFERENCE_ALIGNMENT_IMPLEMENTATION_POLICY,
        },
        stage_exit_criteria: LP_STAGE_EXIT_CRITERIA.to_vec(),
        asset_records,
        external_bridge_policy: lp_external_bridge_policy(),
        diagnostics,
    }
}

pub fn lp_first_usable_readiness_report() -> LpFirstUsableReadinessReport {
    let packet = lp_foundation_packet();
    let acceptance_report = lp_acceptance_report();
    let workspace_entry = lp_workspace_entry();
    let acceptance_cases = lp_acceptance_cases();
    let bridge_plan = lp_external_bridge_plan();

    let required_object_set: HashSet<&'static str> =
        workspace_entry.required_objects.iter().copied().collect();
    let expected_required_object_set: HashSet<&'static str> =
        LP_WORKSPACE_REQUIRED_OBJECTS.into_iter().collect();
    let package_kind_set: HashSet<&'static str> =
        workspace_entry.package_kinds.iter().copied().collect();
    let expected_package_kind_set: HashSet<&'static str> =
        LP_WORKSPACE_PACKAGE_KINDS.into_iter().collect();

    let frozen_object_ready = acceptance_report.formal_object_coverage_ratio >= 1.0
        && acceptance_report.workflow_coverage_ratio >= 1.0
        && acceptance_report.workflow_output_coverage_ratio >= 1.0
        && acceptance_report.workspace_route_coverage_ratio >= 1.0;
    let result_pack_ready = acceptance_report.passed
        && required_object_set == expected_required_object_set
        && package_kind_set == expected_package_kind_set
        && acceptance_cases.len() == packet.sample_names.len()
        && acceptance_cases
            .iter()
            .all(|case| case.result.packet == LP_RESULT_PACKET)
        && acceptance_cases.iter().all(|case| {
            let solve_log_relative_path = format!("{}/solve_log.json", case.sample.asset_path);
            hala_optim_lp_formal_frozen_asset_by_relative_path(&solve_log_relative_path)
                .map(|asset| {
                    asset.packet == LP_LOG_PACKET
                        && asset.logical_asset_id == "solve_log_cache_bundle"
                })
                .unwrap_or(false)
        });

    let (native_shadow_case_count, native_shadow_match_case_count, native_bridge_reason) =
        lp_native_shadow_validation_summary(&acceptance_cases);
    let native_shadow_match_ratio = if native_shadow_case_count > 0 {
        native_shadow_match_case_count as f64 / native_shadow_case_count as f64
    } else {
        0.0
    };
    let revised_simplex_ready = native_shadow_case_count == acceptance_cases.len()
        && native_shadow_match_case_count == acceptance_cases.len()
        && !acceptance_cases.is_empty();

    let mut pending_promotion_capability_ids = Vec::new();
    if !frozen_object_ready {
        pending_promotion_capability_ids.push(LP_CAPABILITY_FROZEN_OBJECTS);
    }
    if !result_pack_ready {
        pending_promotion_capability_ids.push(LP_CAPABILITY_RESULT_AND_LOG_ASSET_PACKS);
    }
    if !revised_simplex_ready {
        pending_promotion_capability_ids.push(LP_CAPABILITY_REVISED_SIMPLEX);
    }

    let blocking_bridge_ids = if bridge_plan.scope.is_empty() {
        Vec::new()
    } else {
        vec![bridge_plan.bridge_id]
    };

    let mut blocking_reasons = Vec::new();
    if !acceptance_report.passed {
        blocking_reasons.push("acceptance_gates");
    }
    if !frozen_object_ready {
        blocking_reasons.push("foundation_coverage");
    }
    if !result_pack_ready {
        blocking_reasons.push("result_object_transport");
    }
    if !revised_simplex_ready {
        blocking_reasons.push("native_shadow_validation");
    }
    if !pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("pending_promotions");
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("external_bridges");
    }

    let mut diagnostics = bridge_plan.diagnostics.clone();
    if revised_simplex_ready {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_FIRST_USABLE_NATIVE_READY",
            LpDiagnosticSeverity::Info,
            "native LP coverage matches all public acceptance cases required for revised-simplex promotion",
            vec![
                (
                    "native_shadow_case_count",
                    native_shadow_case_count.to_string(),
                ),
                (
                    "native_shadow_match_ratio",
                    native_shadow_match_ratio.to_string(),
                ),
            ],
        ));
    } else {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_FIRST_USABLE_NATIVE_BLOCKED",
            LpDiagnosticSeverity::Warning,
            "native LP coverage has not yet demonstrated full first-usable readiness across the public acceptance set",
            vec![
                (
                    "native_shadow_case_count",
                    native_shadow_case_count.to_string(),
                ),
                (
                    "native_shadow_match_case_count",
                    native_shadow_match_case_count.to_string(),
                ),
                (
                    "native_shadow_match_ratio",
                    native_shadow_match_ratio.to_string(),
                ),
                (
                    "native_bridge_reason",
                    native_bridge_reason.unwrap_or_default(),
                ),
            ],
        ));
    }
    if blocking_reasons.is_empty() {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_FIRST_USABLE_READY",
            LpDiagnosticSeverity::Info,
            "LP first-usable capability promotion is ready to exit the frozen stage",
            vec![("pending_promotion_capability_ids", String::new())],
        ));
    } else {
        diagnostics.push(lp_diagnostic(
            "HALA_LP_FIRST_USABLE_BLOCKED",
            LpDiagnosticSeverity::Warning,
            "LP first-usable capability promotion remains blocked",
            vec![
                ("blocking_reasons", blocking_reasons.join(",")),
                (
                    "pending_promotion_capability_ids",
                    pending_promotion_capability_ids.join(","),
                ),
                ("blocking_bridge_ids", blocking_bridge_ids.join(",")),
            ],
        ));
    }

    LpFirstUsableReadinessReport {
        report_id: "lp_first_usable_readiness_report",
        current_stage: packet.stage,
        target_stage: LP_STAGE_FIRST_USABLE,
        target_stage_focus: packet.external_bridge_policy.replacement_plan,
        status: if blocking_reasons.is_empty() {
            "ready"
        } else {
            "blocked"
        },
        acceptance_all_passed: acceptance_report.passed,
        formal_object_coverage_ratio: acceptance_report.formal_object_coverage_ratio,
        workflow_coverage_ratio: acceptance_report.workflow_coverage_ratio,
        workflow_output_coverage_ratio: acceptance_report.workflow_output_coverage_ratio,
        workspace_route_coverage_ratio: acceptance_report.workspace_route_coverage_ratio,
        public_capability_count: packet.public_capabilities.len(),
        internal_validation_capability_count: packet.internal_validation_capabilities.len(),
        deliverable_count: packet.stage_deliverables.len(),
        integration_target_count: packet.integration_targets.len(),
        reference_profile_count: packet.reference_profiles.len(),
        hardware_evaluation_lane_count: packet.hardware_evaluation_lanes.len(),
        native_shadow_case_count,
        native_shadow_match_case_count,
        native_shadow_match_ratio,
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        blocking_reasons,
        diagnostics,
        version_tag: LP_VERSION_TAG,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_golden_section() {
        let (x, _) = golden_section(|x| (x - 2.0).powi(2), 0.0, 5.0, 1e-8);
        assert!((x - 2.0).abs() < 1e-6);
    }
    #[test]
    fn test_bisect() {
        let x = bisect(|x| x * x - 2.0, 0.0, 2.0, 1e-10).unwrap();
        assert!((x - 2.0f64.sqrt()).abs() < 1e-8);
    }
    #[test]
    fn test_nelder_mead() {
        let r = nelder_mead(
            |x| (x[0] - 1.0).powi(2) + (x[1] - 2.0).powi(2),
            &[0.0, 0.0],
            1e-10,
            1000,
        );
        assert!((r.x[0] - 1.0).abs() < 1e-4);
        assert!((r.x[1] - 2.0).abs() < 1e-4);
    }
    #[test]
    fn test_lp_regression_bundle() {
        for sample in lp_regression_samples() {
            let result = lp_solve_bundle(&sample.model).unwrap();
            assert!(lp_acceptance_gate(&result, &sample));
        }
    }
    #[test]
    fn test_lp_foundation_packet() {
        let packet = lp_foundation_packet();
        assert_eq!(packet.packet, LP_FOUNDATION_PACKET);
        assert_eq!(packet.sample_names.len(), 4);
        assert!(packet
            .sample_names
            .contains(&"lp_factory_mix_regression_sample"));
        assert!(packet
            .sample_names
            .contains(&"lp_sparse_load_regression_sample"));
        assert_eq!(packet.acceptance_gates.len(), 6);
        assert!(packet.public_operations.contains(&"workspace_entry"));
        assert!(packet
            .public_commitments
            .contains(&"solve_log_cache_bundle"));
    }
    #[test]
    fn test_lp_acceptance_cases() {
        let cases = lp_acceptance_cases();
        assert_eq!(cases.len(), 4);
        assert!(cases
            .iter()
            .any(|case| case.case_id == "lp_factory_mix_regression_sample"));
        assert!(cases.iter().all(|case| case.passed));
    }
    #[test]
    fn test_lp_acceptance_report_and_workspace_entry() {
        let report = lp_acceptance_report();
        assert!(report.passed);
        assert_eq!(report.case_ids.len(), 4);
        assert_eq!(report.passed_case_ids.len(), 4);
        assert!(report.failed_case_ids.is_empty());
        assert!((report.formal_object_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workflow_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workflow_output_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workspace_route_coverage_ratio - 1.0).abs() < 1e-12);
        assert_eq!(report.gate_results.len(), 6);
        assert!(report.gate_results.iter().all(|gate| gate.passed));
        assert!(report
            .gate_results
            .iter()
            .any(|gate| gate.metric_id == "workflow_output_coverage_ratio"));
        assert!(report
            .gate_results
            .iter()
            .any(|gate| gate.dimension == LpGateDimension::NumericalStability));
        assert!(report
            .gate_results
            .iter()
            .any(|gate| gate.dimension == LpGateDimension::PerformanceCeiling));

        let entry = lp_workspace_entry();
        assert_eq!(entry.entry_id, LP_WORKSPACE_ENTRY_ID);
        assert_eq!(entry.acceptance_report_id, LP_ACCEPTANCE_REPORT_ID);
        assert!(entry.public);
        assert_eq!(entry.route_ids.len(), 3);
        assert!(entry
            .route_ids
            .contains(&"hala.optim.lp.task_scheduler_entry"));
        assert_eq!(entry.package_kinds, LP_WORKSPACE_PACKAGE_KINDS.to_vec());
    }

    #[test]
    fn test_lp_frozen_contract_surfaces_keep_workspace_and_workflow_diagnostics() {
        let workflows = lp_workflow_contracts();
        assert_eq!(workflows[0].entrypoint, "hala_lp_model_object_create");
        assert_eq!(
            workflows[1].output_bindings.get("solve_log_cache_bundle"),
            Some(&"log_bundle")
        );
        assert_eq!(
            workflows[2].output_bindings.get("basis_record"),
            Some(&"result_bundle.basis_record")
        );

        let report = lp_acceptance_report();
        assert!(report.diagnostics.is_empty());

        let entry = lp_workspace_entry();
        assert_eq!(entry.diagnostics.len(), 2);
        assert_eq!(entry.diagnostics[0].code, "HALA_LP_WORKSPACE_ENTRY_READY");
        assert_eq!(
            entry.diagnostics[1].code,
            "HALA_LP_WORKSPACE_ENTRY_WORKFLOWS"
        );
        assert_eq!(entry.diagnostics[0].severity, LpDiagnosticSeverity::Info);
        assert_eq!(entry.diagnostics[1].severity, LpDiagnosticSeverity::Info);
    }

    #[test]
    fn test_lp_workflow_output_failures_detect_contract_drift() {
        let formal_objects = lp_formal_objects();
        let cases = lp_acceptance_cases();
        let mut workflows = lp_workflow_contracts();
        let drifted = workflows
            .iter_mut()
            .find(|workflow| {
                workflow.workflow_id == "solver_selection_and_stopping_criteria_configuration"
            })
            .unwrap();
        drifted.entrypoint = "hala_lp_missing_entrypoint";
        drifted.output_bindings.remove("solve_log_cache_bundle");

        let failures = lp_workflow_output_failures(&workflows, &formal_objects, &cases);
        let drifted_failures = failures
            .get("solver_selection_and_stopping_criteria_configuration")
            .unwrap();

        assert_eq!(
            lp_workflow_output_coverage_ratio(&workflows, &failures),
            2.0 / workflows.len() as f64
        );
        assert_eq!(drifted_failures.len(), cases.len());
        assert!(drifted_failures.iter().all(|(_, reasons)| {
            reasons.contains(&"missing_entrypoint")
                && reasons.contains(&"missing_output_binding")
                && reasons.contains(&"output_binding_mismatch")
        }));
    }

    #[test]
    fn test_lp_workspace_entry_diagnostics_warn_on_failed_cases_and_contract_drift() {
        let routes = lp_workspace_routes();
        let workflows = lp_workflow_contracts();
        let mut report = lp_acceptance_report();
        report.failed_case_ids = vec!["lp_teaching_sample"];
        report.workflow_output_coverage_ratio = 0.5;

        let diagnostics = lp_workspace_entry_diagnostics(&routes, &workflows, &report);
        let diagnostic_codes: Vec<_> = diagnostics
            .iter()
            .map(|diagnostic| diagnostic.code)
            .collect();

        assert_eq!(diagnostic_codes[0], "HALA_LP_WORKSPACE_ENTRY_READY");
        assert_eq!(diagnostic_codes[1], "HALA_LP_WORKSPACE_ENTRY_WORKFLOWS");
        assert!(diagnostic_codes.contains(&"HALA_LP_WORKSPACE_ENTRY_BLOCKED"));
        assert!(diagnostic_codes.contains(&"HALA_LP_WORKSPACE_ENTRY_CONTRACT_DRIFT"));
    }

    #[test]
    fn test_lp_foundation_packet_stage_metadata() {
        let packet = lp_foundation_packet();
        assert!(packet
            .public_capabilities
            .contains(&"lp_workspace_entry_routes"));
        assert!(packet
            .internal_validation_only
            .contains(&LP_CAPABILITY_EXTERNAL_BRIDGE));
        assert!(packet.asset_packets.contains(&LP_LOG_PACKET));
        assert!(packet.runtime_alignment.contains(&"runtime.error_model"));
        assert_eq!(packet.stage_deliverables.len(), 9);
        assert!(packet
            .stage_deliverables
            .iter()
            .any(|deliverable| deliverable.deliverable_id == "foundation_lp_workspace_entry"));
        assert_eq!(packet.promotion_rules.len(), 8);
        assert!(packet
            .promotion_rules
            .iter()
            .any(|rule| rule.capability_id == LP_CAPABILITY_REVISED_SIMPLEX));
        assert_eq!(packet.capability_contracts.len(), 25);
        assert!(packet
            .capability_contracts
            .iter()
            .any(
                |contract| contract.capability_id == LP_CAPABILITY_EXTERNAL_BRIDGE
                    && contract.target_stage == Some(LP_STAGE_FIRST_USABLE)
            ));
        assert_eq!(packet.acceptance_report_id, LP_ACCEPTANCE_REPORT_ID);
        assert_eq!(packet.workspace_entry_id, LP_WORKSPACE_ENTRY_ID);
        assert_eq!(packet.workspace_routes.len(), 3);
        assert!(packet
            .workspace_routes
            .iter()
            .any(|route| route.route_id == "hala.optim.lp.desktop_workspace_entry"));
        assert!(packet
            .asset_records
            .iter()
            .any(|record| record.asset_id == "foundation_bundle"));
        assert!(packet
            .asset_records
            .iter()
            .any(|record| record.asset_id == "capability_contracts"));
        assert!(packet
            .asset_records
            .iter()
            .any(|record| record.asset_id == "external_bridge_plan"
                && record.commitment == LpCommitment::InternalValidation));
        assert!(packet
            .asset_records
            .iter()
            .any(|record| record.asset_id == "first_usable_readiness_report"
                && record.commitment == LpCommitment::InternalValidation));
        assert!(packet.asset_records.iter().any(|record| record.asset_id
            == "qp_research_reproduction_template"
            && record.commitment == LpCommitment::InternalValidation));
        assert_eq!(packet.shared_foundation_alignment.len(), 5);
        assert!(packet
            .shared_foundation_alignment
            .iter()
            .any(|item| item.alignment_id == "runtime_error_model"));
        assert_eq!(
            packet.reference_alignment.workflow_reference,
            LP_REFERENCE_ALIGNMENT_WORKFLOW_REFERENCE
        );
        assert_eq!(
            packet.reference_alignment.capability_thresholds,
            LP_REFERENCE_ALIGNMENT_CAPABILITY_THRESHOLDS.to_vec()
        );
        assert_eq!(
            packet.reference_alignment.implementation_policy,
            LP_REFERENCE_ALIGNMENT_IMPLEMENTATION_POLICY
        );
        assert_eq!(
            packet.external_bridge_policy.external_bridge_scope,
            LP_EXTERNAL_BRIDGE_SCOPE
        );
        assert_eq!(
            packet.external_bridge_policy.replacement_plan,
            LP_EXTERNAL_BRIDGE_REPLACEMENT_PLAN
        );
        assert_eq!(
            packet.external_bridge_policy.exit_condition,
            LP_EXTERNAL_BRIDGE_EXIT_CONDITION
        );
        let diagnostic_codes: Vec<_> = packet
            .diagnostics
            .iter()
            .map(|diagnostic| diagnostic.code)
            .collect();
        assert_eq!(diagnostic_codes.len(), 4);
        assert!(diagnostic_codes.contains(&"HALA_LP_INTERNAL_PATHS"));
        assert!(diagnostic_codes.contains(&"HALA_LP_RUNTIME_ALIGNMENT"));
        assert!(diagnostic_codes.contains(&"HALA_LP_STAGE_DELIVERABLES"));
        assert!(diagnostic_codes.contains(&"HALA_LP_ACCEPTANCE_REPORT_READY"));
        assert!(packet
            .diagnostics
            .iter()
            .all(|diagnostic| { diagnostic.severity == LpDiagnosticSeverity::Info }));
    }
    #[test]
    fn test_lp_asset_catalog_tracks_aggregate_and_acceptance_assets() {
        let catalog = hala_optim_lp_frozen_asset("asset_catalog").unwrap();
        assert!(catalog.contains("\"asset_id\": \"capability_contracts\""));
        assert!(catalog.contains("\"asset_id\": \"external_bridge_plan\""));
        assert!(catalog.contains("\"asset_id\": \"first_usable_readiness_report\""));
        assert!(catalog.contains("\"asset_id\": \"lp_model_object\""));
        assert!(catalog.contains("\"asset_id\": \"foundation_bundle\""));
        assert!(catalog.contains("\"asset_id\": \"lp_teaching_sample_acceptance_case_bundle\""));
        assert!(catalog.contains("\"asset_kind\": \"acceptance_case_bundle\""));
    }
    #[test]
    fn test_lp_frozen_asset_registry() {
        assert_eq!(HALA_OPTIM_LP_FROZEN_ASSET_NAMES.len(), 26);
        assert!(hala_optim_lp_frozen_asset("foundation_packet")
            .unwrap()
            .contains("\"packet\": \"P1-LP-001\""));
        assert!(hala_optim_lp_frozen_asset("acceptance_report")
            .unwrap()
            .contains("\"report_id\": \"acceptance_report.lp.foundation\""));
        assert!(hala_optim_lp_frozen_asset("capability_contracts")
            .unwrap()
            .contains("\"capability_id\": \"formal_lp_model_object\""));
        assert!(hala_optim_lp_frozen_asset("external_bridge_plan")
            .unwrap()
            .contains("\"bridge_id\": \"external_bridge_exit_plan\""));
        assert!(hala_optim_lp_frozen_asset("first_usable_readiness_report")
            .unwrap()
            .contains("\"report_id\": \"lp_first_usable_readiness_report\""));
        assert!(hala_optim_lp_frozen_asset("stage_deliverables")
            .unwrap()
            .contains("\"deliverable_id\": \"foundation_lp_workspace_routes\""));
        assert!(hala_optim_lp_frozen_asset("workspace_routes")
            .unwrap()
            .contains("\"route_id\": \"hala.optim.lp.desktop_workspace_entry\""));
        assert!(hala_optim_lp_frozen_asset("workspace_entry")
            .unwrap()
            .contains("\"entry_id\": \"workspace_entry.lp.foundation\""));
        assert!(hala_optim_lp_frozen_asset("lp_teaching_sample")
            .unwrap()
            .contains("\"name\": \"lp_teaching_sample\""));
        assert!(
            hala_optim_lp_frozen_asset("lp_sparse_load_regression_sample")
                .unwrap()
                .contains("\"name\": \"lp_sparse_load_regression_sample\"")
        );
        assert!(hala_optim_lp_frozen_asset("lp_teaching_template_bundle")
            .unwrap()
            .contains("\"template_id\": \"lp_teaching_template\""));
        assert!(
            hala_optim_lp_frozen_asset("lp_sparse_load_regression_case_bundle")
                .unwrap()
                .contains("\"case_id\": \"lp_sparse_load_regression_sample\"")
        );
        assert!(hala_optim_lp_frozen_asset("missing").is_none());
    }

    #[test]
    fn test_lp_formal_frozen_asset_registry() {
        let assets = hala_optim_lp_formal_frozen_assets();
        assert_eq!(assets.len(), 48);

        let workspace = hala_optim_lp_formal_frozen_asset("workspace_entry_entry").unwrap();
        assert_eq!(
            workspace.relative_path,
            "desktop_shell.workspace/lp_foundation_workspace_entry/entry.json"
        );
        assert_eq!(workspace.logical_asset_id, "workspace_entry");
        assert_eq!(workspace.commitment, LpCommitment::Public);
        assert!(workspace
            .contents
            .contains("\"entry_id\": \"workspace_entry.lp.foundation\""));

        let capability_contracts =
            hala_optim_lp_formal_frozen_asset("capability_contracts_catalog").unwrap();
        assert_eq!(
            capability_contracts.relative_path,
            "foundation_bundle/capability_contracts/catalog.json"
        );
        assert_eq!(
            capability_contracts.logical_asset_id,
            "capability_contracts"
        );
        assert!(capability_contracts
            .contents
            .contains("\"capability_id\": \"external_bridge_exit_plan\""));

        let external_bridge_plan =
            hala_optim_lp_formal_frozen_asset("external_bridge_plan_plan").unwrap();
        assert_eq!(
            external_bridge_plan.relative_path,
            "foundation_bundle/external_bridge_plan/plan.json"
        );
        assert_eq!(
            external_bridge_plan.logical_asset_id,
            "external_bridge_plan"
        );
        assert_eq!(
            external_bridge_plan.commitment,
            LpCommitment::InternalValidation
        );
        assert!(external_bridge_plan
            .contents
            .contains("\"bridge_id\": \"external_bridge_exit_plan\""));

        let readiness_report =
            hala_optim_lp_formal_frozen_asset("first_usable_readiness_report_report").unwrap();
        assert_eq!(
            readiness_report.relative_path,
            "foundation_bundle/first_usable_readiness_report/report.json"
        );
        assert_eq!(
            readiness_report.logical_asset_id,
            "first_usable_readiness_report"
        );
        assert_eq!(
            readiness_report.commitment,
            LpCommitment::InternalValidation
        );
        assert!(readiness_report
            .contents
            .contains("\"report_id\": \"lp_first_usable_readiness_report\""));

        let formal_model = hala_optim_lp_formal_frozen_asset("formal_lp_model_object").unwrap();
        assert_eq!(
            formal_model.relative_path,
            "optimization_result_object_pack/lp_model_object/object.json"
        );
        assert_eq!(formal_model.logical_asset_id, "lp_model_object");
        assert!(formal_model
            .contents
            .contains("\"model_name\": \"lp_teaching_sample\""));

        let sparse_model =
            hala_optim_lp_formal_frozen_asset("lp_sparse_load_regression_sample_model").unwrap();
        assert_eq!(sparse_model.packet, LP_MODEL_PACKET);
        assert!(sparse_model
            .contents
            .contains("\"storage_kind\": \"sparse_csr\""));

        let qp_template =
            hala_optim_lp_formal_frozen_asset("qp_research_reproduction_template_bundle").unwrap();
        assert_eq!(qp_template.commitment, LpCommitment::InternalValidation);
        assert!(qp_template
            .contents
            .contains("\"template_id\": \"qp_research_reproduction_template\""));

        let result_json =
            hala_optim_lp_formal_frozen_asset_json("lp_factory_mix_regression_sample_result")
                .unwrap();
        assert!(result_json.contains("\"model_name\": \"lp_factory_mix_regression_sample\""));
        assert!(hala_optim_lp_formal_frozen_asset("missing_formal_asset").is_none());
    }

    #[test]
    fn test_lp_formal_frozen_asset_relative_path_and_logical_id_lookups() {
        let packet_alias =
            hala_optim_lp_formal_frozen_asset_by_relative_path("foundation_packet.json").unwrap();
        let packet_canonical = hala_optim_lp_formal_frozen_asset_by_relative_path(
            "foundation_bundle/foundation_packet/packet.json",
        )
        .unwrap();
        assert_eq!(packet_alias.asset_name, "foundation_packet_packet");
        assert_eq!(packet_alias.relative_path, packet_canonical.relative_path);
        assert_eq!(packet_alias.logical_asset_id, "foundation_packet");

        let workspace = hala_optim_lp_formal_frozen_asset_by_relative_path(
            "desktop_shell.workspace/lp_foundation_workspace_entry/entry.json",
        )
        .unwrap();
        assert_eq!(workspace.asset_name, "workspace_entry_entry");
        assert_eq!(workspace.packet, LP_FOUNDATION_PACKET);
        assert_eq!(workspace.commitment, LpCommitment::Public);

        let workspace_json = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            r"desktop_shell.workspace\lp_foundation_workspace_entry\entry.json",
        )
        .unwrap();
        assert!(workspace_json.contains("\"entry_id\": \"workspace_entry.lp.foundation\""));
        let report_json_alias =
            hala_optim_lp_formal_frozen_asset_json_by_relative_path("acceptance_report.json")
                .unwrap();
        let report_json_canonical = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            "foundation_bundle/acceptance_report/report.json",
        )
        .unwrap();
        assert_eq!(report_json_alias, report_json_canonical);

        let sparse_sample_alias = hala_optim_lp_formal_frozen_asset_by_relative_path(
            "lp_sparse_load_regression_sample/sample.json",
        )
        .unwrap();
        let sparse_sample_canonical = hala_optim_lp_formal_frozen_asset_by_relative_path(
            "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/sample.json",
        )
        .unwrap();
        assert_eq!(
            sparse_sample_alias.asset_name,
            "lp_sparse_load_regression_sample_sample"
        );
        assert_eq!(
            sparse_sample_alias.relative_path,
            sparse_sample_canonical.relative_path
        );

        let sparse_model_alias = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            "lp_sparse_load_regression_sample/model.json",
        )
        .unwrap();
        let sparse_model_canonical = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/model.json",
        )
        .unwrap();
        assert_eq!(sparse_model_alias, sparse_model_canonical);

        assert!(hala_optim_lp_formal_frozen_asset_by_relative_path(
            "desktop_shell.workspace/lp_foundation_workspace_entry/missing.json"
        )
        .is_none());

        let capability_contract_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("capability_contracts");
        assert_eq!(capability_contract_assets.len(), 1);
        assert_eq!(capability_contract_assets[0].packet, LP_FOUNDATION_PACKET);

        let bridge_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("external_bridge_plan");
        assert_eq!(bridge_assets.len(), 1);
        assert_eq!(bridge_assets[0].packet, LP_FOUNDATION_PACKET);
        assert_eq!(
            bridge_assets[0].commitment,
            LpCommitment::InternalValidation
        );

        let readiness_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("first_usable_readiness_report");
        assert_eq!(readiness_assets.len(), 1);
        assert_eq!(readiness_assets[0].packet, LP_FOUNDATION_PACKET);
        assert_eq!(
            readiness_assets[0].commitment,
            LpCommitment::InternalValidation
        );

        let model_assets = hala_optim_lp_formal_frozen_assets_by_logical_id("lp_model_object");
        assert_eq!(model_assets.len(), 5);
        assert!(model_assets
            .iter()
            .all(|asset| asset.packet == LP_MODEL_PACKET));
        assert!(model_assets
            .iter()
            .all(|asset| asset.commitment == LpCommitment::Public));
        let model_jsons = hala_optim_lp_formal_frozen_asset_jsons_by_logical_id("lp_model_object");
        assert_eq!(model_jsons.len(), model_assets.len());
        assert_eq!(
            model_jsons,
            model_assets
                .iter()
                .map(|asset| asset.contents)
                .collect::<Vec<_>>()
        );
        assert!(model_jsons
            .iter()
            .all(|payload| payload.contains("\"packet\": \"P1-LP-MODEL-001\"")));
        assert!(hala_optim_lp_formal_frozen_asset_jsons_by_logical_id("missing_asset").is_empty());

        let archive_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("constraint_matrix_archive");
        assert_eq!(archive_assets.len(), 1);
        assert_eq!(
            archive_assets[0].relative_path,
            "model_and_solve_log_cache_bundle/constraint_matrix_archive/archive.json"
        );

        let result_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("result_object_bundle");
        assert_eq!(result_assets.len(), 5);
        assert!(result_assets
            .iter()
            .all(|asset| asset.packet == LP_RESULT_PACKET));
        assert!(result_assets
            .iter()
            .all(|asset| asset.commitment == LpCommitment::Public));

        let solve_log_assets =
            hala_optim_lp_formal_frozen_assets_by_logical_id("solve_log_cache_bundle");
        assert_eq!(solve_log_assets.len(), 5);
        assert!(solve_log_assets
            .iter()
            .all(|asset| asset.packet == LP_LOG_PACKET));
    }

    #[test]
    fn test_lp_checked_in_frozen_asset_compat_lookup_wrappers() {
        assert_eq!(
            hala_optim_lp_frozen_asset_json("foundation_packet"),
            hala_optim_lp_frozen_asset("foundation_packet")
        );

        let assets = hala_optim_lp_frozen_asset_files();
        assert_eq!(assets.len(), hala_optim_lp_formal_frozen_assets().len());

        let workspace = hala_optim_lp_frozen_asset_file("workspace_entry_entry").unwrap();
        assert_eq!(workspace.logical_asset_id, "workspace_entry");
        assert_eq!(
            workspace.relative_path,
            "desktop_shell.workspace/lp_foundation_workspace_entry/entry.json"
        );

        let packet_alias =
            hala_optim_lp_frozen_asset_by_relative_path("foundation_packet.json").unwrap();
        assert_eq!(packet_alias.asset_name, "foundation_packet_packet");

        let sparse_sample_alias = hala_optim_lp_frozen_asset_by_relative_path(
            "lp_sparse_load_regression_sample/sample.json",
        )
        .unwrap();
        assert_eq!(
            sparse_sample_alias.asset_name,
            "lp_sparse_load_regression_sample_sample"
        );

        let report_json_alias =
            hala_optim_lp_frozen_asset_json_by_relative_path("acceptance_report.json").unwrap();
        let report_json_canonical = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            "foundation_bundle/acceptance_report/report.json",
        )
        .unwrap();
        assert_eq!(report_json_alias, report_json_canonical);

        let sparse_acceptance_alias = hala_optim_lp_frozen_asset_json_by_relative_path(
            "lp_sparse_load_regression_sample/acceptance.json",
        )
        .unwrap();
        let sparse_acceptance_canonical = hala_optim_lp_formal_frozen_asset_json_by_relative_path(
            "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/acceptance.json",
        )
        .unwrap();
        assert_eq!(sparse_acceptance_alias, sparse_acceptance_canonical);

        let model_assets = hala_optim_lp_frozen_assets_by_logical_id("lp_model_object");
        let model_jsons = hala_optim_lp_frozen_asset_jsons_by_logical_id("lp_model_object");
        assert_eq!(model_assets.len(), 5);
        assert_eq!(model_jsons.len(), model_assets.len());
        assert!(model_assets
            .iter()
            .all(|asset| asset.packet == LP_MODEL_PACKET));
        assert!(model_jsons
            .iter()
            .all(|payload| payload.contains("\"packet\": \"P1-LP-MODEL-001\"")));

        assert!(hala_optim_lp_frozen_asset_by_relative_path("missing.json").is_none());
        assert!(hala_optim_lp_frozen_asset_jsons_by_logical_id("missing_asset").is_empty());
    }

    #[test]
    fn test_lp_checked_in_frozen_asset_disk_loaders_support_alias_paths_and_asset_roots() {
        let asset_root = hala_optim_lp_checked_in_asset_root();
        assert!(asset_root.ends_with(Path::new("assets").join("lp.freeze.v1")));

        let packet = hala_optim_lp_load_formal_frozen_asset("foundation_packet_packet", None)
            .unwrap()
            .unwrap();
        assert_eq!(
            packet,
            hala_optim_lp_formal_frozen_asset_json("foundation_packet_packet").unwrap()
        );

        let report_alias =
            hala_optim_lp_load_frozen_asset_by_relative_path("acceptance_report.json", None)
                .unwrap()
                .unwrap();
        let report_canonical = hala_optim_lp_load_formal_frozen_asset_by_relative_path(
            "foundation_bundle/acceptance_report/report.json",
            None,
        )
        .unwrap()
        .unwrap();
        assert_eq!(report_alias, report_canonical);
        assert_eq!(
            report_alias,
            hala_optim_lp_formal_frozen_asset_json("acceptance_report_report").unwrap()
        );

        let sparse_sample_alias = hala_optim_lp_load_frozen_asset_by_relative_path(
            "lp_sparse_load_regression_sample/sample.json",
            None,
        )
        .unwrap()
        .unwrap();
        let sparse_sample_canonical = hala_optim_lp_load_formal_frozen_asset_by_relative_path(
            "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/sample.json",
            None,
        )
        .unwrap()
        .unwrap();
        assert_eq!(sparse_sample_alias, sparse_sample_canonical);

        let model_jsons =
            hala_optim_lp_load_frozen_assets_by_logical_id("lp_model_object", None).unwrap();
        assert_eq!(
            model_jsons,
            hala_optim_lp_formal_frozen_asset_jsons_by_logical_id("lp_model_object")
                .into_iter()
                .map(str::to_owned)
                .collect::<Vec<_>>()
        );
        assert!(
            hala_optim_lp_load_frozen_assets_by_logical_id("missing_asset", None)
                .unwrap()
                .is_empty()
        );
        assert!(
            hala_optim_lp_load_formal_frozen_asset("missing_formal_asset", None)
                .unwrap()
                .is_none()
        );

        let unique_suffix = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let temp_root = std::env::temp_dir().join(format!(
            "hala-optim-lp-frozen-assets-{}-{unique_suffix}",
            std::process::id()
        ));
        let custom_report_path = temp_root
            .join("foundation_bundle")
            .join("acceptance_report")
            .join("report.json");
        let _ = fs::remove_dir_all(&temp_root);
        fs::create_dir_all(custom_report_path.parent().unwrap()).unwrap();
        fs::write(
            &custom_report_path,
            "{\n  \"loaded_from\": \"custom_root\"\n}\n",
        )
        .unwrap();
        let custom_report = hala_optim_lp_load_formal_frozen_asset_by_relative_path(
            "acceptance_report.json",
            Some(temp_root.as_path()),
        )
        .unwrap()
        .unwrap();
        assert_eq!(custom_report, "{\n  \"loaded_from\": \"custom_root\"\n}\n");
        fs::remove_dir_all(&temp_root).unwrap();
    }

    #[test]
    fn test_lp_archive_formal_frozen_assets_write_canonical_registry_payloads() {
        let unique_suffix = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let temp_root = std::env::temp_dir().join(format!(
            "hala-optim-lp-formal-archive-{}-{unique_suffix}",
            std::process::id()
        ));
        let _ = fs::remove_dir_all(&temp_root);

        let written = hala_optim_lp_archive_formal_frozen_assets(&temp_root).unwrap();
        assert_eq!(written.len(), hala_optim_lp_formal_frozen_assets().len());

        let report_path = temp_root.join("foundation_bundle/acceptance_report/report.json");
        assert_eq!(written.get("acceptance_report_report"), Some(&report_path));
        assert_eq!(
            fs::read_to_string(&report_path).unwrap(),
            hala_optim_lp_formal_frozen_asset_json("acceptance_report_report").unwrap()
        );

        let sparse_model_path =
            temp_root.join("industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/model.json");
        assert_eq!(
            written.get("lp_sparse_load_regression_sample_model"),
            Some(&sparse_model_path)
        );
        assert_eq!(
            fs::read_to_string(&sparse_model_path).unwrap(),
            hala_optim_lp_formal_frozen_asset_json("lp_sparse_load_regression_sample_model")
                .unwrap()
        );

        fs::remove_dir_all(&temp_root).unwrap();
    }

    #[test]
    fn test_lp_archive_frozen_asset_wrappers_support_single_asset_and_logical_id_scopes() {
        let unique_suffix = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let temp_root = std::env::temp_dir().join(format!(
            "hala-optim-lp-frozen-archive-{}-{unique_suffix}",
            std::process::id()
        ));
        let _ = fs::remove_dir_all(&temp_root);

        let workspace_entry =
            hala_optim_lp_archive_frozen_asset("workspace_entry_entry", &temp_root).unwrap();
        let workspace_path =
            temp_root.join("desktop_shell.workspace/lp_foundation_workspace_entry/entry.json");
        assert_eq!(workspace_entry, Some(workspace_path.clone()));
        assert_eq!(
            fs::read_to_string(&workspace_path).unwrap(),
            hala_optim_lp_formal_frozen_asset_json("workspace_entry_entry").unwrap()
        );

        let model_assets =
            hala_optim_lp_archive_frozen_assets_by_logical_id("lp_model_object", &temp_root)
                .unwrap();
        assert_eq!(model_assets.len(), 5);
        assert_eq!(
            model_assets.get("lp_sparse_load_regression_sample_model"),
            Some(&temp_root.join(
                "industrial_case_and_regression_sample_bundle/lp_sparse_load_regression_sample/model.json"
            ))
        );
        assert!(
            hala_optim_lp_archive_frozen_assets_by_logical_id("missing_asset", &temp_root)
                .unwrap()
                .is_empty()
        );
        assert!(
            hala_optim_lp_archive_frozen_asset("missing_formal_asset", &temp_root)
                .unwrap()
                .is_none()
        );

        fs::remove_dir_all(&temp_root).unwrap();
    }

    #[test]
    fn test_lp_first_usable_readiness_report_tracks_blockers() {
        let report = lp_first_usable_readiness_report();

        assert_eq!(report.report_id, "lp_first_usable_readiness_report");
        assert_eq!(report.current_stage, LP_STAGE_FOUNDATION_FROZEN);
        assert_eq!(report.target_stage, LP_STAGE_FIRST_USABLE);
        assert_eq!(
            report.target_stage_focus,
            LP_EXTERNAL_BRIDGE_REPLACEMENT_PLAN
        );
        assert_eq!(report.status, "blocked");
        assert_eq!(report.version_tag, LP_VERSION_TAG);

        assert!(report.acceptance_all_passed);
        assert!((report.formal_object_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workflow_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workflow_output_coverage_ratio - 1.0).abs() < 1e-12);
        assert!((report.workspace_route_coverage_ratio - 1.0).abs() < 1e-12);

        assert_eq!(report.public_capability_count, LP_PUBLIC_CAPABILITIES.len());
        assert_eq!(
            report.internal_validation_capability_count,
            LP_INTERNAL_VALIDATION_CAPABILITIES.len()
        );
        assert_eq!(report.deliverable_count, 9);
        assert_eq!(report.integration_target_count, LP_WORKSPACE_TARGETS.len());
        assert_eq!(report.reference_profile_count, LP_REFERENCE_PROFILES.len());
        assert_eq!(
            report.hardware_evaluation_lane_count,
            LP_HARDWARE_EVALUATION_LANES.len()
        );

        assert_eq!(report.native_shadow_case_count, 0);
        assert_eq!(report.native_shadow_match_case_count, 0);
        assert_eq!(report.native_shadow_match_ratio, 0.0);

        assert_eq!(
            report.pending_promotion_capability_ids,
            vec![LP_CAPABILITY_REVISED_SIMPLEX]
        );
        assert_eq!(
            report.blocking_bridge_ids,
            vec![LP_CAPABILITY_EXTERNAL_BRIDGE]
        );
        assert!(report
            .blocking_reasons
            .contains(&"native_shadow_validation"));
        assert!(report.blocking_reasons.contains(&"pending_promotions"));
        assert!(report.blocking_reasons.contains(&"external_bridges"));
        assert!(!report.blocking_reasons.contains(&"acceptance_gates"));
        assert!(!report.blocking_reasons.contains(&"result_object_transport"));
        assert!(!report.blocking_reasons.contains(&"foundation_coverage"));

        let diagnostic_codes: Vec<_> = report
            .diagnostics
            .iter()
            .map(|diagnostic| diagnostic.code)
            .collect();
        assert!(diagnostic_codes.contains(&"HALA_LP_EXTERNAL_BRIDGE_SCOPE"));
        assert!(diagnostic_codes.contains(&"HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT"));
        assert!(diagnostic_codes.contains(&"HALA_LP_EXTERNAL_BRIDGE_EXIT"));
        assert!(diagnostic_codes.contains(&"HALA_LP_FIRST_USABLE_NATIVE_BLOCKED"));
        assert!(diagnostic_codes.contains(&"HALA_LP_FIRST_USABLE_BLOCKED"));

        let native_blocked = report
            .diagnostics
            .iter()
            .find(|diagnostic| diagnostic.code == "HALA_LP_FIRST_USABLE_NATIVE_BLOCKED")
            .expect("native blocked diagnostic should exist");
        assert!(native_blocked
            .context
            .iter()
            .any(|entry| { entry.key == "native_shadow_case_count" && entry.value == "0" }));
        assert!(native_blocked.context.iter().any(|entry| {
            entry.key == "native_bridge_reason"
                && entry.value.contains("foundation-frozen asset assembly")
        }));
    }

    #[test]
    fn test_lp_capability_contracts_track_public_internal_and_bridge_promotions() {
        let contracts = lp_capability_contracts();

        assert_eq!(contracts.len(), 25);

        let public_contract = contracts
            .iter()
            .find(|contract| contract.capability_id == "formal_lp_model_object")
            .unwrap();
        assert_eq!(public_contract.governance_asset_path, LP_MODEL_ASSET_PATH);
        assert_eq!(public_contract.current_stage, LP_STAGE_FOUNDATION_FROZEN);
        assert_eq!(public_contract.current_commitment, LpCommitment::Public);
        assert!(public_contract.public);
        assert_eq!(public_contract.target_commitment, None);
        assert_eq!(public_contract.target_stage, None);
        assert_eq!(public_contract.promotion_condition, None);

        let result_pack_contract = contracts
            .iter()
            .find(|contract| contract.capability_id == LP_CAPABILITY_RESULT_AND_LOG_ASSET_PACKS)
            .unwrap();
        assert_eq!(
            result_pack_contract.governance_asset_path,
            LP_PROMOTION_RULES_ASSET_PATH
        );
        assert_eq!(
            result_pack_contract.current_commitment,
            LpCommitment::Public
        );
        assert!(result_pack_contract.public);
        assert_eq!(
            result_pack_contract.target_commitment,
            Some(LP_TARGET_FIRST_USABLE_MAINLINE)
        );
        assert_eq!(
            result_pack_contract.target_stage,
            Some(LP_STAGE_FIRST_USABLE)
        );
        assert_eq!(
            result_pack_contract.promotion_condition,
            Some("optimization_result_object_pack, model_and_solve_log_cache_bundle, and industrial_case_and_regression_sample_bundle are reused directly by public workflows without temporary scripts or private cache semantics")
        );

        let revised_simplex_contract = contracts
            .iter()
            .find(|contract| contract.capability_id == LP_CAPABILITY_REVISED_SIMPLEX)
            .unwrap();
        assert_eq!(
            revised_simplex_contract.current_commitment,
            LpCommitment::InternalValidation
        );
        assert!(!revised_simplex_contract.public);
        assert_eq!(
            revised_simplex_contract.target_commitment,
            Some(LP_TARGET_PUBLIC_MAINLINE)
        );
        assert_eq!(
            revised_simplex_contract.target_stage,
            Some(LP_STAGE_FIRST_USABLE)
        );

        let bridge_contract = contracts
            .iter()
            .find(|contract| contract.capability_id == LP_CAPABILITY_EXTERNAL_BRIDGE)
            .unwrap();
        assert_eq!(
            bridge_contract.current_commitment,
            LpCommitment::InternalValidation
        );
        assert!(!bridge_contract.public);
        assert_eq!(
            bridge_contract.target_commitment,
            Some(LP_TARGET_PUBLIC_MAINLINE)
        );
        assert_eq!(bridge_contract.target_stage, Some(LP_STAGE_FIRST_USABLE));
        assert_eq!(
            bridge_contract.promotion_condition,
            Some(LP_EXTERNAL_BRIDGE_EXIT_CONDITION)
        );
    }

    #[test]
    fn test_lp_external_bridge_plan_tracks_scope_exit_conditions_and_diagnostics() {
        let plan = lp_external_bridge_plan();

        assert_eq!(plan.bridge_id, LP_CAPABILITY_EXTERNAL_BRIDGE);
        assert_eq!(plan.active_bridge, LP_EXTERNAL_BRIDGE_SCOPE);
        assert_eq!(plan.replacement_stage, LP_STAGE_FIRST_USABLE);
        assert_eq!(plan.replacement_plan, LP_EXTERNAL_BRIDGE_REPLACEMENT_PLAN);
        assert_eq!(
            plan.exit_conditions,
            vec![
                LP_EXTERNAL_BRIDGE_EXIT_CONDITION,
                "revised_simplex_profile_promoted_to_public_mainline",
                "public_lp_workflows_no_longer_depend_on_shadow_validation_only_paths",
            ]
        );
        assert_eq!(plan.commitment, LpCommitment::InternalValidation);
        assert!(plan.scope.contains(&LP_EXTERNAL_BRIDGE_SCOPE));
        assert!(plan.scope.contains(&"native_shadow_validation"));

        let diagnostic_codes: Vec<_> = plan
            .diagnostics
            .iter()
            .map(|diagnostic| diagnostic.code)
            .collect();
        assert_eq!(diagnostic_codes.len(), 3);
        assert_eq!(diagnostic_codes[0], "HALA_LP_EXTERNAL_BRIDGE_SCOPE");
        assert_eq!(diagnostic_codes[1], "HALA_LP_EXTERNAL_BRIDGE_REPLACEMENT");
        assert_eq!(diagnostic_codes[2], "HALA_LP_EXTERNAL_BRIDGE_EXIT");
        assert_eq!(plan.diagnostics[0].severity, LpDiagnosticSeverity::Warning);
    }
}
