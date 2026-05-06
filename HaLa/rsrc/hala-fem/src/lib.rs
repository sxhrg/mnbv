//! HaLa FEM — Finite Element Method for structural analysis

// ── 2D Truss element ──

use std::collections::BTreeSet;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub struct Truss2D {
    pub nodes: Vec<(f64, f64)>,
    pub elements: Vec<(usize, usize, f64, f64)>, // (n1, n2, E, A)
    pub forces: Vec<(usize, usize, f64)>,        // (node, dof, value)
    pub fixed: Vec<(usize, usize)>,
}

pub struct TrussResult {
    pub displacements: Vec<f64>,
    pub member_forces: Vec<f64>,
    pub reactions: Vec<f64>,
}

impl Truss2D {
    pub fn new() -> Self {
        Truss2D {
            nodes: Vec::new(),
            elements: Vec::new(),
            forces: Vec::new(),
            fixed: Vec::new(),
        }
    }
    pub fn add_node(&mut self, x: f64, y: f64) -> usize {
        let id = self.nodes.len();
        self.nodes.push((x, y));
        id
    }
    pub fn add_element(&mut self, n1: usize, n2: usize, e: f64, a: f64) {
        self.elements.push((n1, n2, e, a));
    }
    pub fn add_force(&mut self, node: usize, dof: usize, val: f64) {
        self.forces.push((node, dof, val));
    }
    pub fn fix(&mut self, node: usize, dof: usize) {
        self.fixed.push((node, dof));
    }

    pub fn solve(&self) -> Result<TrussResult, &'static str> {
        let ndof = self.nodes.len() * 2;
        let mut k = vec![vec![0.0; ndof]; ndof];
        let mut f = vec![0.0; ndof];
        for &(n1, n2, e, a) in &self.elements {
            let (x1, y1) = self.nodes[n1];
            let (x2, y2) = self.nodes[n2];
            let dx = x2 - x1;
            let dy = y2 - y1;
            let l = (dx * dx + dy * dy).sqrt();
            let c = dx / l;
            let s = dy / l;
            let kl = e * a / l;
            let ke = [
                [c * c, c * s, -c * c, -c * s],
                [c * s, s * s, -c * s, -s * s],
                [-c * c, -c * s, c * c, c * s],
                [-c * s, -s * s, c * s, s * s],
            ];
            let dofs = [n1 * 2, n1 * 2 + 1, n2 * 2, n2 * 2 + 1];
            for i in 0..4 {
                for j in 0..4 {
                    k[dofs[i]][dofs[j]] += kl * ke[i][j];
                }
            }
        }
        for &(node, dof, val) in &self.forces {
            f[node * 2 + dof] = val;
        }
        let penalty = 1e20;
        for &(node, dof) in &self.fixed {
            k[node * 2 + dof][node * 2 + dof] += penalty;
        }
        let u = gauss_solve(&k, &f)?;
        let mut member_forces = Vec::new();
        for &(n1, n2, e, a) in &self.elements {
            let (x1, y1) = self.nodes[n1];
            let (x2, y2) = self.nodes[n2];
            let dx = x2 - x1;
            let dy = y2 - y1;
            let l = (dx * dx + dy * dy).sqrt();
            let c = dx / l;
            let s = dy / l;
            let du = (u[n2 * 2] - u[n1 * 2]) * c + (u[n2 * 2 + 1] - u[n1 * 2 + 1]) * s;
            member_forces.push(e * a / l * du);
        }
        let reactions: Vec<f64> = (0..ndof)
            .map(|i| {
                let mut r = -f[i];
                for j in 0..ndof {
                    r += k[i][j] * u[j];
                }
                r
            })
            .collect();
        Ok(TrussResult {
            displacements: u,
            member_forces,
            reactions,
        })
    }
}

// ── 2D Frame element ──

pub struct Frame2D {
    pub nodes: Vec<(f64, f64)>,
    pub elements: Vec<(usize, usize, f64, f64, f64)>, // (n1, n2, E, A, I)
    pub forces: Vec<(usize, usize, f64)>,
    pub fixed: Vec<(usize, usize)>,
}

impl Frame2D {
    pub fn new() -> Self {
        Frame2D {
            nodes: Vec::new(),
            elements: Vec::new(),
            forces: Vec::new(),
            fixed: Vec::new(),
        }
    }
    pub fn add_node(&mut self, x: f64, y: f64) -> usize {
        let id = self.nodes.len();
        self.nodes.push((x, y));
        id
    }
    pub fn add_element(&mut self, n1: usize, n2: usize, e: f64, a: f64, i: f64) {
        self.elements.push((n1, n2, e, a, i));
    }
    pub fn add_force(&mut self, node: usize, dof: usize, val: f64) {
        self.forces.push((node, dof, val));
    }
    pub fn fix(&mut self, node: usize, dof: usize) {
        self.fixed.push((node, dof));
    }

    pub fn solve(&self) -> Result<Vec<f64>, &'static str> {
        let ndof = self.nodes.len() * 3; // u, v, theta per node
        let mut kg = vec![vec![0.0; ndof]; ndof];
        let mut fg = vec![0.0; ndof];
        for &(n1, n2, e, a, ii) in &self.elements {
            let (x1, y1) = self.nodes[n1];
            let (x2, y2) = self.nodes[n2];
            let dx = x2 - x1;
            let dy = y2 - y1;
            let l = (dx * dx + dy * dy).sqrt();
            let c = dx / l;
            let s = dy / l;
            let ea_l = e * a / l;
            let ei_l3 = e * ii / (l * l * l);
            // Local stiffness (6x6)
            let mut kl = [[0.0f64; 6]; 6];
            kl[0][0] = ea_l;
            kl[0][3] = -ea_l;
            kl[3][0] = -ea_l;
            kl[3][3] = ea_l;
            kl[1][1] = 12.0 * ei_l3;
            kl[1][2] = 6.0 * ei_l3 * l;
            kl[1][4] = -12.0 * ei_l3;
            kl[1][5] = 6.0 * ei_l3 * l;
            kl[2][1] = 6.0 * ei_l3 * l;
            kl[2][2] = 4.0 * e * ii / l;
            kl[2][4] = -6.0 * ei_l3 * l;
            kl[2][5] = 2.0 * e * ii / l;
            kl[4][1] = -12.0 * ei_l3;
            kl[4][2] = -6.0 * ei_l3 * l;
            kl[4][4] = 12.0 * ei_l3;
            kl[4][5] = -6.0 * ei_l3 * l;
            kl[5][1] = 6.0 * ei_l3 * l;
            kl[5][2] = 2.0 * e * ii / l;
            kl[5][4] = -6.0 * ei_l3 * l;
            kl[5][5] = 4.0 * e * ii / l;
            // Transform
            let t = [
                [c, s, 0.0, 0.0, 0.0, 0.0],
                [-s, c, 0.0, 0.0, 0.0, 0.0],
                [0.0, 0.0, 1.0, 0.0, 0.0, 0.0],
                [0.0, 0.0, 0.0, c, s, 0.0],
                [0.0, 0.0, 0.0, -s, c, 0.0],
                [0.0, 0.0, 0.0, 0.0, 0.0, 1.0],
            ];
            // K_global = T^T * K_local * T
            let mut temp = [[0.0f64; 6]; 6];
            for i in 0..6 {
                for j in 0..6 {
                    for p in 0..6 {
                        temp[i][j] += kl[i][p] * t[p][j];
                    }
                }
            }
            let mut ke = [[0.0f64; 6]; 6];
            for i in 0..6 {
                for j in 0..6 {
                    for p in 0..6 {
                        ke[i][j] += t[p][i] * temp[p][j];
                    }
                }
            }
            let dofs = [
                n1 * 3,
                n1 * 3 + 1,
                n1 * 3 + 2,
                n2 * 3,
                n2 * 3 + 1,
                n2 * 3 + 2,
            ];
            for i in 0..6 {
                for j in 0..6 {
                    kg[dofs[i]][dofs[j]] += ke[i][j];
                }
            }
        }
        for &(node, dof, val) in &self.forces {
            fg[node * 3 + dof] = val;
        }
        let penalty = 1e20;
        for &(node, dof) in &self.fixed {
            kg[node * 3 + dof][node * 3 + dof] += penalty;
        }
        gauss_solve(&kg, &fg)
    }
}

fn gauss_solve(a: &[Vec<f64>], b: &[f64]) -> Result<Vec<f64>, &'static str> {
    let n = b.len();
    let mut aug: Vec<Vec<f64>> = a
        .iter()
        .enumerate()
        .map(|(i, row)| {
            let mut r = row.clone();
            r.push(b[i]);
            r
        })
        .collect();
    for col in 0..n {
        let max_row = (col..n)
            .max_by(|&i, &j| aug[i][col].abs().partial_cmp(&aug[j][col].abs()).unwrap())
            .unwrap();
        aug.swap(col, max_row);
        if aug[col][col].abs() < 1e-30 {
            return Err("Singular");
        }
        for row in (col + 1)..n {
            let f = aug[row][col] / aug[col][col];
            for j in col..=n {
                aug[row][j] -= f * aug[col][j];
            }
        }
    }
    let mut x = vec![0.0; n];
    for i in (0..n).rev() {
        x[i] = aug[i][n];
        for j in (i + 1)..n {
            x[i] -= aug[i][j] * x[j];
        }
        x[i] /= aug[i][i];
    }
    Ok(x)
}

pub const HALA_FEM_FOUNDATION_PACKET: &str = "P1-FEM-VARIATIONAL-001";
pub const HALA_FEM_FOUNDATION_VERSION_SEMANTICS: &str = "hala.fem.variational.foundation.v1";
pub const HALA_FEM_VARIATIONAL_VERSION_TAG: &str = "hala.fem.variational.v1";
pub const HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID: &str =
    "foundation_stage_bundle.weak_form_variational_framework";
pub const HALA_FEM_FOUNDATION_MANIFEST_ASSET: &str = "variational_foundation_freeze.json";
pub const HALA_FEM_TASK_SHEET_ASSET: &str = "variational_task_sheet.jsonl";
pub const HALA_FEM_WORKSPACE_ENTRY_ASSET: &str = "variational_workspace_entry.json";
pub const HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET: &str = "variational_diagnostic_contract.json";
pub const HALA_FEM_PERFORMANCE_BASELINE_ASSET: &str = "variational_performance_baseline.json";
pub const HALA_FEM_PUBLIC_WORKFLOW_GUIDE_ASSET: &str = "variational_public_workflow_guide.json";
pub const HALA_FEM_REFERENCE_WORKFLOW_GUIDE_ASSET: &str =
    "variational_reference_workflow_guide.json";
pub const HALA_FEM_HARDWARE_PROMOTION_PLAN_ASSET: &str = "variational_hardware_promotion_plan.json";
pub const HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_ASSET: &str =
    "variational_external_bridge_exit_plan.json";
pub const HALA_FEM_FIRST_USABLE_READINESS_ASSET: &str = "variational_first_usable_readiness.json";
pub const HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_foundation_freeze.json";
pub const HALA_FEM_TASK_SHEET_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_task_sheet.jsonl";
pub const HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET: &str =
    "rsrc/hala-fem/workspace_entry/variational_workspace_entry.json";
pub const HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_diagnostic_contract.json";
pub const HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_performance_baseline.json";
pub const HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_public_workflow_guide.json";
pub const HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_reference_workflow_guide.json";
pub const HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_hardware_promotion_plan.json";
pub const HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_external_bridge_exit_plan.json";
pub const HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET: &str =
    "rsrc/hala-fem/assets/variational_first_usable_readiness.json";
pub const HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET: &str =
    "desktop_shell.workspace/variational_workspace_entry";
pub const HALA_FEM_VARIATIONAL_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/variational_foundation_freeze.json");
pub const HALA_FEM_VARIATIONAL_TASK_SHEET_JSONL: &str =
    include_str!("../assets/variational_task_sheet.jsonl");
pub const HALA_FEM_VARIATIONAL_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/variational_workspace_entry.json");
pub const HALA_FEM_VARIATIONAL_DIAGNOSTIC_CONTRACT_JSON: &str =
    include_str!("../assets/variational_diagnostic_contract.json");
pub const HALA_FEM_VARIATIONAL_PERFORMANCE_BASELINE_JSON: &str =
    include_str!("../assets/variational_performance_baseline.json");
pub const HALA_FEM_VARIATIONAL_PUBLIC_WORKFLOW_GUIDE_JSON: &str =
    include_str!("../assets/variational_public_workflow_guide.json");
pub const HALA_FEM_VARIATIONAL_REFERENCE_WORKFLOW_GUIDE_JSON: &str =
    include_str!("../assets/variational_reference_workflow_guide.json");
pub const HALA_FEM_VARIATIONAL_HARDWARE_PROMOTION_PLAN_JSON: &str =
    include_str!("../assets/variational_hardware_promotion_plan.json");
pub const HALA_FEM_VARIATIONAL_EXTERNAL_BRIDGE_EXIT_PLAN_JSON: &str =
    include_str!("../assets/variational_external_bridge_exit_plan.json");
pub const HALA_FEM_VARIATIONAL_FIRST_USABLE_READINESS_JSON: &str =
    include_str!("../assets/variational_first_usable_readiness.json");

pub const HALA_FEM_PUBLIC_CAPABILITIES: [&str; 15] = [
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
    "stable_json_asset_import_export",
];

pub const HALA_FEM_INTERNAL_VALIDATION_CAPABILITIES: [&str; 7] = [
    "comsol_workflow_migration_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold",
    "avx2_element_integration_batch_evaluation",
    "avx512_assembly_and_sparse_solver_evaluation",
    "cuda_element_integration_and_postprocess_evaluation",
    "external_bridge_exit_plan",
];

pub const HALA_FEM_RUNTIME_ALIGNMENT: [&str; 5] = [
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
];

pub const HALA_FEM_INTEGRATION_TARGETS: [&str; 3] =
    ["desktop_shell.workspace", "task_scheduler", "project_space"];

pub const HALA_FEM_REFERENCE_PROFILES: [&str; 3] = [
    "comsol_multiphysics_workflow_reference",
    "ansys_mechanical_capability_threshold",
    "fenicsx_result_interpretation_threshold",
];

pub const HALA_FEM_HARDWARE_LANES: [&str; 4] = [
    "python_dense_reference",
    "avx2_element_integration_batch",
    "avx512_assembly_sparse_batch",
    "cuda_element_integration_postprocess",
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFemStage {
    FoundationFreeze,
    FirstUsable,
    CrossModule,
    PerformanceClosure,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFemCommitmentLevel {
    PublicMainline,
    InternalValidation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HalaFemPromotionOutcome {
    PromotePublicMainline,
    KeepInternalValidation,
    RetireAndReplace,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemFormalObject {
    pub object_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaFemCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemFormalAssetPack {
    pub pack_id: &'static str,
    pub asset_root: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemWorkflowContract {
    pub workflow_id: &'static str,
    pub required_objects: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub unit: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemTaskSheetEntry {
    pub task_id: &'static str,
    pub title: &'static str,
    pub scenario: &'static str,
    pub primary_role: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub required_outputs: &'static [&'static str],
    pub asset_paths: &'static [&'static str],
    pub acceptance_case_ids: &'static [&'static str],
    pub commitment: HalaFemCommitmentLevel,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemAcceptanceCase {
    pub case_id: &'static str,
    pub stage: HalaFemStage,
    pub scenario: &'static str,
    pub workflow_lanes: &'static [&'static str],
    pub sample_id: &'static str,
    pub required_objects: &'static [&'static str],
    pub formal_object_coverage_threshold: f64,
    pub workflow_coverage_threshold: f64,
    pub solver_residual_threshold: f64,
    pub reference_error_threshold: f64,
    pub condition_estimate_threshold: f64,
    pub peak_storage_bytes_per_dof_threshold: f64,
    pub public_case: bool,
    pub reference_profile: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemAcceptanceReport {
    pub report_id: &'static str,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub public_task_sheet_ratio: f64,
    pub public_acceptance_case_pass_ratio: f64,
    pub solver_residual_ratio: f64,
    pub reference_error_ratio: f64,
    pub condition_estimate: f64,
    pub peak_storage_bytes_per_dof: f64,
    pub passed: bool,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemGateEvaluation {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_id: &'static str,
    pub comparator: &'static str,
    pub threshold: f64,
    pub observed: f64,
    pub passed: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemTemplateAsset {
    pub template_id: &'static str,
    pub asset_path: &'static str,
    pub commitment: HalaFemCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemStageDeliverable {
    pub deliverable_id: &'static str,
    pub category: &'static str,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemSharedFoundationReusePoint {
    pub reuse_id: &'static str,
    pub foundation_owner: &'static str,
    pub foundation_asset: &'static str,
    pub reuse_kind: &'static str,
    pub purpose: &'static str,
    pub required_objects: &'static [&'static str],
    pub workflow_lanes: &'static [&'static str],
    pub diagnostic_tags: &'static [&'static str],
    pub commitment: HalaFemCommitmentLevel,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemExternalBridge {
    pub bridge_id: &'static str,
    pub upstream: &'static str,
    pub scope: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemCapabilityPromotionRule {
    pub capability_id: &'static str,
    pub current_commitment: HalaFemCommitmentLevel,
    pub target_stage: HalaFemStage,
    pub target_outcome: HalaFemPromotionOutcome,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemCapabilityContract {
    pub capability_id: &'static str,
    pub display_name: &'static str,
    pub commitment: HalaFemCommitmentLevel,
    pub stage: HalaFemStage,
    pub public_entry: bool,
    pub workflow_lanes: &'static [&'static str],
    pub required_objects: &'static [&'static str],
    pub evidence_assets: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub promotion_rule_ref: &'static str,
    pub scope_summary: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemRegressionSampleContract {
    pub sample_id: &'static str,
    pub scenario: &'static str,
    pub public_sample: bool,
    pub result_asset_path: &'static str,
    pub cache_asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemResultObjectPack {
    pub pack_id: &'static str,
    pub sample_id: &'static str,
    pub primary_result_name: &'static str,
    pub result_shape: &'static str,
    pub result_preview: &'static str,
    pub weak_form_object_id: &'static str,
    pub formulation_archive_id: &'static str,
    pub constraint_record_ids: &'static [&'static str],
    pub interpretation_report_id: &'static str,
    pub workspace_targets: &'static [&'static str],
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemAssemblySolveCachePack {
    pub pack_id: &'static str,
    pub sample_id: &'static str,
    pub assembly_route: &'static str,
    pub hardware_lane: &'static str,
    pub solver_name: &'static str,
    pub matrix_shape: &'static str,
    pub rhs_shape: &'static str,
    pub total_dof: usize,
    pub free_dof: usize,
    pub nnz_estimate: usize,
    pub estimated_peak_storage_bytes: usize,
    pub solver_residual_ratio: f64,
    pub reference_error_ratio: f64,
    pub condition_estimate: f64,
    pub asset_path: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemAcceptanceEvaluation {
    pub case_id: &'static str,
    pub sample_id: &'static str,
    pub result_pack_id: &'static str,
    pub cache_pack_id: &'static str,
    pub missing_objects: &'static [&'static str],
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub solver_residual_ratio: f64,
    pub reference_error_ratio: f64,
    pub condition_estimate: f64,
    pub peak_storage_bytes_per_dof: f64,
    pub passed: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub packet: &'static str,
    pub regression_samples: &'static [&'static str],
    pub acceptance_report_id: &'static str,
    pub integration_targets: &'static [&'static str],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemFoundationDocument {
    pub document_id: &'static str,
    pub display_name: &'static str,
    pub category: &'static str,
    pub stage: HalaFemStage,
    pub commitment: HalaFemCommitmentLevel,
    pub asset_path: &'static str,
    pub payload: &'static str,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemPublicWorkflowEntry {
    pub entry_id: &'static str,
    pub target_stage: HalaFemStage,
    pub task_sheet_entry: HalaFemTaskSheetEntry,
    pub acceptance_case: HalaFemAcceptanceCase,
    pub acceptance_evaluation: HalaFemAcceptanceEvaluation,
    pub regression_sample: HalaFemRegressionSampleContract,
    pub result_object_pack: HalaFemResultObjectPack,
    pub cache_pack: HalaFemAssemblySolveCachePack,
    pub workspace_entry: HalaFemWorkspaceEntry,
    pub execution_route: &'static str,
    pub bridge_free: bool,
    pub ready_for_first_usable: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFemPublicWorkflowRun {
    pub request_id: String,
    pub workflow_entry: HalaFemPublicWorkflowEntry,
    pub regression_sample: HalaFemRegressionSampleContract,
    pub result_object_pack: HalaFemResultObjectPack,
    pub cache_pack: HalaFemAssemblySolveCachePack,
    pub acceptance_evaluation: HalaFemAcceptanceEvaluation,
    pub workspace_entry: HalaFemWorkspaceEntry,
    pub written_assets: Vec<PathBuf>,
    pub materialized_root: Option<PathBuf>,
    pub diagnostic_tags: Vec<&'static str>,
    pub bridge_free: bool,
    pub ready_for_first_usable: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFemFirstUsableReadinessReport {
    pub report_id: &'static str,
    pub current_stage: HalaFemStage,
    pub target_stage: HalaFemStage,
    pub target_stage_focus: &'static str,
    pub status: &'static str,
    pub foundation_ready: bool,
    pub acceptance_all_passed: bool,
    pub formal_object_coverage_ratio: f64,
    pub workflow_coverage_ratio: f64,
    pub public_acceptance_case_pass_ratio: f64,
    pub public_workflow_count: usize,
    pub ready_public_workflow_count: usize,
    pub bridge_free_public_workflow_count: usize,
    pub public_capability_count: usize,
    pub internal_validation_capability_count: usize,
    pub deliverable_count: usize,
    pub integration_target_count: usize,
    pub reference_profile_count: usize,
    pub hardware_lane_count: usize,
    pub pending_promotion_capability_ids: Vec<&'static str>,
    pub blocking_bridge_ids: Vec<&'static str>,
    pub blocking_reasons: Vec<&'static str>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct HalaFemFoundationStageBundle {
    pub bundle_id: &'static str,
    pub stage: HalaFemStage,
    pub foundation_packet: &'static HalaFemFoundationContracts,
    pub stage_deliverables: &'static [HalaFemStageDeliverable],
    pub foundation_documents: &'static [HalaFemFoundationDocument],
    pub task_sheet: &'static [HalaFemTaskSheetEntry],
    pub regression_samples: &'static [HalaFemRegressionSampleContract],
    pub result_object_packs: &'static [HalaFemResultObjectPack],
    pub assembly_solve_cache_packs: &'static [HalaFemAssemblySolveCachePack],
    pub acceptance_report: HalaFemAcceptanceReport,
    pub workspace_entry: HalaFemWorkspaceEntry,
    pub first_usable_readiness_report: HalaFemFirstUsableReadinessReport,
    pub formal_file_assets: &'static [HalaFemFormalAssetDescriptor],
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct HalaFemFormalAssetDescriptor {
    pub asset_id: &'static str,
    pub kind: &'static str,
    pub storage: &'static str,
    pub file_asset: &'static str,
    pub logical_asset: Option<&'static str>,
    pub members: &'static [&'static str],
    pub commitment: HalaFemCommitmentLevel,
    pub sample_id: Option<&'static str>,
    pub report_id: Option<&'static str>,
    pub entry_id: Option<&'static str>,
    pub public: Option<bool>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct HalaFemFoundationAssetStatus {
    pub asset_path: &'static str,
    pub resolved_path: PathBuf,
    pub exists: bool,
    pub in_sync: bool,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HalaFemFoundationContracts {
    pub packet: &'static str,
    pub stage: HalaFemStage,
    pub version_semantics: &'static str,
    pub public_capabilities: &'static [&'static str],
    pub internal_validation_capabilities: &'static [&'static str],
    pub capability_contracts: &'static [HalaFemCapabilityContract],
    pub formal_objects: &'static [HalaFemFormalObject],
    pub formal_asset_packs: &'static [HalaFemFormalAssetPack],
    pub workflows: &'static [HalaFemWorkflowContract],
    pub acceptance_gates: &'static [HalaFemAcceptanceGate],
    pub task_sheet: &'static [HalaFemTaskSheetEntry],
    pub acceptance_cases: &'static [HalaFemAcceptanceCase],
    pub acceptance_report: HalaFemAcceptanceReport,
    pub template_assets: &'static [HalaFemTemplateAsset],
    pub stage_deliverables: &'static [HalaFemStageDeliverable],
    pub external_bridges: &'static [HalaFemExternalBridge],
    pub capability_promotion_rules: &'static [HalaFemCapabilityPromotionRule],
    pub shared_foundation_reuse_points: &'static [HalaFemSharedFoundationReusePoint],
    pub runtime_alignment: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
    pub reference_profiles: &'static [&'static str],
    pub hardware_lanes: &'static [&'static str],
    pub regression_samples: &'static [HalaFemRegressionSampleContract],
    pub result_object_packs: &'static [HalaFemResultObjectPack],
    pub assembly_solve_cache_packs: &'static [HalaFemAssemblySolveCachePack],
    pub acceptance_gate_evaluations: &'static [HalaFemGateEvaluation],
    pub acceptance_evaluations: &'static [HalaFemAcceptanceEvaluation],
}

pub const HALA_FEM_FORMAL_OBJECTS: [HalaFemFormalObject; 4] = [
    HalaFemFormalObject {
        object_id: "weak_form_object",
        asset_path: "pde_fem_result_object_pack/weak_form_object",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemFormalObject {
        object_id: "variational_formulation_archive",
        asset_path: "assembly_and_solver_cache_pack/variational_formulation_archive",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemFormalObject {
        object_id: "constraint_record",
        asset_path: "pde_fem_result_object_pack/constraint_record",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemFormalObject {
        object_id: "interpretation_report",
        asset_path: "pde_fem_result_object_pack/interpretation_report",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
];

pub const HALA_FEM_FORMAL_ASSET_PACKS: [HalaFemFormalAssetPack; 3] = [
    HalaFemFormalAssetPack {
        pack_id: "pde_fem_result_object_pack",
        asset_root: "pde_fem_result_object_pack",
    },
    HalaFemFormalAssetPack {
        pack_id: "assembly_and_solver_cache_pack",
        asset_root: "assembly_and_solver_cache_pack",
    },
    HalaFemFormalAssetPack {
        pack_id: "multiphysics_regression_sample_pack",
        asset_root: "multiphysics_regression_sample_pack",
    },
];

pub const HALA_FEM_WORKFLOWS: [HalaFemWorkflowContract; 3] = [
    HalaFemWorkflowContract {
        workflow_id: "pde_modeling_and_weak_boundary_confirmation",
        required_objects: &[
            "weak_form_object",
            "constraint_record",
            "variational_formulation_archive",
        ],
    },
    HalaFemWorkflowContract {
        workflow_id: "geometry_mesh_and_material_asset_loading",
        required_objects: &["weak_form_object", "variational_formulation_archive"],
    },
    HalaFemWorkflowContract {
        workflow_id: "discretization_strategy_and_solver_configuration",
        required_objects: &[
            "weak_form_object",
            "variational_formulation_archive",
            "constraint_record",
            "interpretation_report",
        ],
    },
];

pub const HALA_FEM_ACCEPTANCE_GATES: [HalaFemAcceptanceGate; 8] = [
    HalaFemAcceptanceGate {
        gate_id: "formal_object_coverage",
        dimension: "functional_completeness",
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "workflow_coverage",
        dimension: "functional_completeness",
        metric_id: "workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "public_task_sheet_coverage",
        dimension: "functional_completeness",
        metric_id: "public_task_sheet_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "public_acceptance_case_pass",
        dimension: "functional_completeness",
        metric_id: "public_acceptance_case_pass_ratio",
        comparator: ">=",
        threshold: 1.0,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "solver_residual",
        dimension: "numerical_stability",
        metric_id: "solver_residual_ratio",
        comparator: "<=",
        threshold: 1.0e-9,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "reference_error",
        dimension: "numerical_stability",
        metric_id: "reference_error_ratio",
        comparator: "<=",
        threshold: 1.0e-10,
        unit: "ratio",
    },
    HalaFemAcceptanceGate {
        gate_id: "condition_estimate",
        dimension: "numerical_stability",
        metric_id: "condition_estimate",
        comparator: "<=",
        threshold: 1.0e10,
        unit: "condition_number",
    },
    HalaFemAcceptanceGate {
        gate_id: "peak_storage_bytes_per_dof",
        dimension: "performance_ceiling",
        metric_id: "peak_storage_bytes_per_dof",
        comparator: "<=",
        threshold: 32768.0,
        unit: "bytes_per_dof",
    },
];

pub const HALA_FEM_TASK_SHEET: [HalaFemTaskSheetEntry; 2] = [
    HalaFemTaskSheetEntry {
        task_id: "task.fem.weak_form.teaching.001",
        title: "Weak Form Teaching Example",
        scenario: "weak_form_and_variational_framework_teaching_example",
        primary_role: "finite_element_application_researcher",
        workflow_lanes: &[
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ],
        required_outputs: &[
            "weak_form_object",
            "variational_formulation_archive",
            "constraint_record",
            "interpretation_report",
            "result_object_pack",
            "assembly_solve_cache_pack",
            "workspace_entry",
        ],
        asset_paths: &[
            "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
            "pde_fem_result_object_pack/result_object_pack/teaching_example",
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
            "desktop_shell.workspace/variational_workspace_entry",
        ],
        acceptance_case_ids: &["acceptance_case.fem_variational_teaching_example"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        reference_profile: "comsol_multiphysics_workflow_reference",
    },
    HalaFemTaskSheetEntry {
        task_id: "task.fem.mesh_research.001",
        title: "Mesh And Element Research Reproduction",
        scenario: "mesh_and_element_management_research_reproduction",
        primary_role: "finite_element_algorithm_engineer",
        workflow_lanes: &[
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ],
        required_outputs: &[
            "weak_form_object",
            "variational_formulation_archive",
            "constraint_record",
            "interpretation_report",
            "result_object_pack",
            "assembly_solve_cache_pack",
            "workspace_entry",
        ],
        asset_paths: &[
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
            "pde_fem_result_object_pack/result_object_pack/research_reproduction",
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
            "desktop_shell.workspace/variational_workspace_entry",
        ],
        acceptance_case_ids: &["acceptance_case.fem_variational_research_patch_test"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        reference_profile: "fenicsx_result_interpretation_threshold",
    },
];

pub const HALA_FEM_ACCEPTANCE_CASES: [HalaFemAcceptanceCase; 2] = [
    HalaFemAcceptanceCase {
        case_id: "acceptance_case.fem_variational_teaching_example",
        stage: HalaFemStage::FoundationFreeze,
        scenario: "scalar diffusion teaching example",
        workflow_lanes: &[
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ],
        sample_id: "fem_variational_teaching_example",
        required_objects: &[
            "weak_form_object",
            "variational_formulation_archive",
            "constraint_record",
            "interpretation_report",
        ],
        formal_object_coverage_threshold: 1.0,
        workflow_coverage_threshold: 1.0,
        solver_residual_threshold: 1.0e-9,
        reference_error_threshold: 1.0e-10,
        condition_estimate_threshold: 1.0e10,
        peak_storage_bytes_per_dof_threshold: 32768.0,
        public_case: true,
        reference_profile: "comsol_multiphysics_workflow_reference",
    },
    HalaFemAcceptanceCase {
        case_id: "acceptance_case.fem_variational_research_patch_test",
        stage: HalaFemStage::FoundationFreeze,
        scenario: "linear elasticity patch-test research reproduction",
        workflow_lanes: &[
            "pde_modeling_and_weak_boundary_confirmation",
            "geometry_mesh_and_material_asset_loading",
            "discretization_strategy_and_solver_configuration",
        ],
        sample_id: "fem_variational_research_patch_test",
        required_objects: &[
            "weak_form_object",
            "variational_formulation_archive",
            "constraint_record",
            "interpretation_report",
        ],
        formal_object_coverage_threshold: 1.0,
        workflow_coverage_threshold: 1.0,
        solver_residual_threshold: 1.0e-9,
        reference_error_threshold: 1.0e-10,
        condition_estimate_threshold: 1.0e10,
        peak_storage_bytes_per_dof_threshold: 32768.0,
        public_case: true,
        reference_profile: "fenicsx_result_interpretation_threshold",
    },
];

pub const HALA_FEM_ACCEPTANCE_REPORT: HalaFemAcceptanceReport = HalaFemAcceptanceReport {
    report_id: "acceptance_report.weak_form_variational_framework",
    formal_object_coverage_ratio: 1.0,
    workflow_coverage_ratio: 1.0,
    public_task_sheet_ratio: 1.0,
    public_acceptance_case_pass_ratio: 1.0,
    solver_residual_ratio: 3.199209588347123e-16,
    reference_error_ratio: 2.214887977831648e-16,
    condition_estimate: 15.292525833950934,
    peak_storage_bytes_per_dof: 292.8,
    passed: true,
    asset_path: "multiphysics_regression_sample_pack/acceptance_report",
};

pub const HALA_FEM_TEMPLATE_ASSETS: [HalaFemTemplateAsset; 4] = [
    HalaFemTemplateAsset {
        template_id: "variational_teaching_example",
        asset_path: "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemTemplateAsset {
        template_id: "mesh_element_research_reproduction",
        asset_path:
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemTemplateAsset {
        template_id: "hardware_promotion_evaluation",
        asset_path: HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        commitment: HalaFemCommitmentLevel::InternalValidation,
    },
    HalaFemTemplateAsset {
        template_id: "external_bridge_exit_plan",
        asset_path: HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        commitment: HalaFemCommitmentLevel::InternalValidation,
    },
];

pub const HALA_FEM_STAGE_DELIVERABLES: [HalaFemStageDeliverable; 10] = [
    HalaFemStageDeliverable {
        deliverable_id: "foundation_function_contracts",
        category: "function",
        asset_path: "pde_fem_result_object_pack",
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_performance_baseline",
        category: "performance",
        asset_path: HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_diagnostic_contracts",
        category: "diagnostics",
        asset_path: HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_reference_documentation",
        category: "documentation",
        asset_path: HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_task_sheet_bundle",
        category: "workflow_tasks",
        asset_path: HALA_FEM_TASK_SHEET_FILE_ASSET,
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_template_assets",
        category: "templates",
        asset_path: "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_public_samples",
        category: "public_samples",
        asset_path:
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_acceptance_bundle",
        category: "acceptance",
        asset_path: "multiphysics_regression_sample_pack/acceptance_report",
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_bridge_exit_checklist",
        category: "bridge_exit",
        asset_path: HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
    },
    HalaFemStageDeliverable {
        deliverable_id: "foundation_workspace_entry",
        category: "workspace_entry",
        asset_path: "desktop_shell.workspace/variational_workspace_entry",
    },
];

pub const HALA_FEM_SHARED_FOUNDATION_REUSE_POINTS: [HalaFemSharedFoundationReusePoint; 5] = [
    HalaFemSharedFoundationReusePoint {
        reuse_id: "shared_runtime_error_model",
        foundation_owner: "unified_runtime_and_error_model",
        foundation_asset: "runtime.error_model",
        reuse_kind: "error_model",
        purpose: "reuse the shared runtime error envelope for weak-form parsing, assembly validation, and result-package publication",
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        diagnostic_tags: &["shared_runtime_error_model", "formal_object_contract"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemSharedFoundationReusePoint {
        reuse_id: "shared_runtime_diagnostic_tags",
        foundation_owner: "unified_runtime_and_error_model",
        foundation_asset: "runtime.diagnostic_tags",
        reuse_kind: "diagnostic_tags",
        purpose: "reuse the shared diagnostic taxonomy for weak boundary confirmation, solver stability, and interpretation report wording",
        required_objects: &["weak_form_object", "constraint_record", "interpretation_report"],
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        diagnostic_tags: &["shared_runtime_error_model", "shared_diagnostic_tags"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemSharedFoundationReusePoint {
        reuse_id: "shared_memory_object_pool",
        foundation_owner: "unified_memory_allocator_and_object_pool",
        foundation_asset: "memory.object_pool",
        reuse_kind: "allocation",
        purpose: "reuse the shared object-pool policy for transient assembly buffers and solver-cache lifetimes instead of a private FEM cache model",
        required_objects: &["variational_formulation_archive", "constraint_record", "interpretation_report"],
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        diagnostic_tags: &["shared_object_pool", "assembly_cache_reuse"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemSharedFoundationReusePoint {
        reuse_id: "shared_tensor_sparse_container",
        foundation_owner: "array_tensor_and_sparse_container",
        foundation_asset: "array.tensor_sparse_container",
        reuse_kind: "tensor_sparse_container",
        purpose: "reuse the shared tensor and sparse-container contract for coefficient fields, local matrices, and result/cache payload transport",
        required_objects: &["weak_form_object", "variational_formulation_archive", "interpretation_report"],
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        diagnostic_tags: &["tensor_sparse_container", "formal_asset_pack"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
    HalaFemSharedFoundationReusePoint {
        reuse_id: "shared_numeric_special_function_core",
        foundation_owner: "numeric_and_special_function_core",
        foundation_asset: "numeric.special_function_core",
        reuse_kind: "numeric_kernel",
        purpose: "reuse the shared numeric kernel path for quadrature evaluation, basis-related coefficients, and postprocess reference checks",
        required_objects: &["weak_form_object", "variational_formulation_archive", "interpretation_report"],
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        diagnostic_tags: &["numeric_special_function_core", "reference_check"],
        commitment: HalaFemCommitmentLevel::PublicMainline,
    },
];

pub const HALA_FEM_EXTERNAL_BRIDGES: [HalaFemExternalBridge; 4] = [
    HalaFemExternalBridge { bridge_id: "comsol_workflow_reference_bridge", upstream: "COMSOL Multiphysics", scope: "workflow organization, migration wording, and teaching sample acceptance reference only" },
    HalaFemExternalBridge { bridge_id: "ansys_mechanical_capability_threshold_bridge", upstream: "Ansys Mechanical", scope: "capability thresholds, result explanation wording, and hardware-promotion comparison only" },
    HalaFemExternalBridge { bridge_id: "fenicsx_result_interpretation_bridge", upstream: "FEniCSx", scope: "template assets and result interpretation standards only" },
    HalaFemExternalBridge { bridge_id: "fenics_runtime_validation_bridge", upstream: "FEniCS_dolfin", scope: "internal validation of weak form assembly and baseline solution checks only" },
];

pub const HALA_FEM_CAPABILITY_PROMOTION_RULES: [HalaFemCapabilityPromotionRule; 7] = [
    HalaFemCapabilityPromotionRule {
        capability_id: "comsol_workflow_migration_reference",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::FirstUsable,
        target_outcome: HalaFemPromotionOutcome::RetireAndReplace,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "ansys_mechanical_capability_threshold",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::CrossModule,
        target_outcome: HalaFemPromotionOutcome::KeepInternalValidation,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "fenicsx_result_interpretation_threshold",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::CrossModule,
        target_outcome: HalaFemPromotionOutcome::RetireAndReplace,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "avx2_element_integration_batch_evaluation",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::PerformanceClosure,
        target_outcome: HalaFemPromotionOutcome::PromotePublicMainline,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "avx512_assembly_and_sparse_solver_evaluation",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::PerformanceClosure,
        target_outcome: HalaFemPromotionOutcome::PromotePublicMainline,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "cuda_element_integration_and_postprocess_evaluation",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::PerformanceClosure,
        target_outcome: HalaFemPromotionOutcome::PromotePublicMainline,
    },
    HalaFemCapabilityPromotionRule {
        capability_id: "external_bridge_exit_plan",
        current_commitment: HalaFemCommitmentLevel::InternalValidation,
        target_stage: HalaFemStage::FirstUsable,
        target_outcome: HalaFemPromotionOutcome::RetireAndReplace,
    },
];

pub const HALA_FEM_CAPABILITY_CONTRACTS: [HalaFemCapabilityContract; 22] = [
    HalaFemCapabilityContract {
        capability_id: "formal_weak_form_object",
        display_name: "Formal Weak Form Object",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object"],
        evidence_assets: &["pde_fem_result_object_pack/weak_form_object"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline contract freezing weak-form objects as the formal PDE and weak-boundary entry surface",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_variational_formulation_archive",
        display_name: "Formal Variational Formulation Archive",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["variational_formulation_archive"],
        evidence_assets: &["assembly_and_solver_cache_pack/variational_formulation_archive"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline contract freezing the archive handoff between PDE modeling, mesh and material loading, and solver configuration",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_constraint_record",
        display_name: "Formal Constraint Record",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["constraint_record"],
        evidence_assets: &["pde_fem_result_object_pack/constraint_record"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline contract freezing weak and strong boundary records with shared runtime diagnostics",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_interpretation_report",
        display_name: "Formal Interpretation Report",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["interpretation_report"],
        evidence_assets: &["pde_fem_result_object_pack/interpretation_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline contract freezing result explanation, gate metrics, and researcher-facing interpretation wording",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_variational_task_sheet",
        display_name: "Formal Variational Task Sheet",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &[HALA_FEM_TASK_SHEET_FILE_ASSET],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline task-sheet entry points freeze the formal teaching and research workflows for algorithm engineers and application researchers",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_asset_pack_contracts",
        display_name: "Formal Asset Pack Contracts",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["pde_fem_result_object_pack", "assembly_and_solver_cache_pack", "multiphysics_regression_sample_pack"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline asset-pack contracts freeze result, cache, and regression sample bundle boundaries for reuse across the FEM workflow",
    },
    HalaFemCapabilityContract {
        capability_id: "foundation_acceptance_report",
        display_name: "Foundation Acceptance Report",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["multiphysics_regression_sample_pack/acceptance_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline acceptance reporting freezes quantified functional, numerical, and performance gates for long-term regression",
    },
    HalaFemCapabilityContract {
        capability_id: "foundation_stage_deliverables",
        display_name: "Foundation Stage Deliverables",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &[HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET, HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET, HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET, HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET, HALA_FEM_TASK_SHEET_FILE_ASSET, "multiphysics_regression_sample_pack/acceptance_report", HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET, "desktop_shell.workspace/variational_workspace_entry"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline stage deliverables freeze the functional, diagnostic, documentation, bridge-exit, template, sample, and workspace outputs required in the foundation phase",
    },
    HalaFemCapabilityContract {
        capability_id: "formal_variational_workspace_entry",
        display_name: "Formal Variational Workspace Entry",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["desktop_shell.workspace/variational_workspace_entry"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline workspace entry freezes the desktop shell, task scheduler, and project-space handoff for FEM foundation assets",
    },
    HalaFemCapabilityContract {
        capability_id: "workflow_pde_modeling_and_weak_boundary_confirmation",
        display_name: "Workflow: PDE Modeling And Weak Boundary Confirmation",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation"],
        required_objects: &["weak_form_object", "constraint_record", "variational_formulation_archive"],
        evidence_assets: &["pde_fem_result_object_pack/weak_form_object", "pde_fem_result_object_pack/constraint_record", "assembly_and_solver_cache_pack/variational_formulation_archive"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline PDE modeling freezes the weak-form object, boundary confirmation record, and archive outputs as a formal workflow lane",
    },
    HalaFemCapabilityContract {
        capability_id: "workflow_geometry_mesh_and_material_asset_loading",
        display_name: "Workflow: Geometry Mesh And Material Asset Loading",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["geometry_mesh_and_material_asset_loading"],
        required_objects: &["weak_form_object", "variational_formulation_archive"],
        evidence_assets: &["assembly_and_solver_cache_pack/variational_formulation_archive", "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline geometry, mesh, and material loading freezes the archive path that bridges asset loading into assembly and solve preparation",
    },
    HalaFemCapabilityContract {
        capability_id: "workflow_discretization_strategy_and_solver_configuration",
        display_name: "Workflow: Discretization Strategy And Solver Configuration",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["pde_fem_result_object_pack/interpretation_report", "pde_fem_result_object_pack/result_object_pack", "assembly_and_solver_cache_pack/assembly_solve_cache_pack", "desktop_shell.workspace/variational_workspace_entry"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline discretization and solver configuration freezes result, cache, interpretation, and workspace outputs as a formal workflow lane",
    },
    HalaFemCapabilityContract {
        capability_id: "public_teaching_example_template",
        display_name: "Public Teaching Example Template",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["multiphysics_regression_sample_pack/variational_sample_pack/teaching_example"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline teaching examples freeze a user-facing weak-form workflow template that application researchers can run without low-level implementation knowledge",
    },
    HalaFemCapabilityContract {
        capability_id: "public_research_reproduction_template",
        display_name: "Public Research Reproduction Template",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &["multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline research reproduction freezes a patch-test workflow template for algorithm engineers validating mesh and element behavior",
    },
    HalaFemCapabilityContract {
        capability_id: "stable_json_asset_import_export",
        display_name: "Stable JSON Asset Import Export",
        commitment: HalaFemCommitmentLevel::PublicMainline,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: true,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &[HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET, HALA_FEM_TASK_SHEET_FILE_ASSET, HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET, HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET, HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET, HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "",
        scope_summary: "public mainline JSON contracts freeze manifest, task-sheet, and workspace serialization as the official import-export path instead of temporary scripts",
    },
    HalaFemCapabilityContract {
        capability_id: "comsol_workflow_migration_reference",
        display_name: "COMSOL Workflow Migration Reference",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &[HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET, HALA_FEM_TASK_SHEET_FILE_ASSET, "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example", "desktop_shell.workspace/variational_workspace_entry"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "comsol_workflow_migration_reference",
        scope_summary: "internal validation-only workflow reference used to compare organization and migration wording until HaLa-owned assets fully replace external guidance",
    },
    HalaFemCapabilityContract {
        capability_id: "ansys_mechanical_capability_threshold",
        display_name: "Ansys Mechanical Capability Threshold",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["interpretation_report"],
        evidence_assets: &["assembly_and_solver_cache_pack/assembly_solve_cache_pack", "multiphysics_regression_sample_pack/acceptance_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "ansys_mechanical_capability_threshold",
        scope_summary: "internal validation-only threshold used to benchmark capability expectations without becoming the default implementation or acceptance authority",
    },
    HalaFemCapabilityContract {
        capability_id: "fenicsx_result_interpretation_threshold",
        display_name: "FEniCSx Result Interpretation Threshold",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["interpretation_report"],
        evidence_assets: &["pde_fem_result_object_pack/interpretation_report", "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "fenicsx_result_interpretation_threshold",
        scope_summary: "internal validation-only reference used to calibrate interpretation wording and template expectations until HaLa-owned explanations stand on their own",
    },
    HalaFemCapabilityContract {
        capability_id: "avx2_element_integration_batch_evaluation",
        display_name: "AVX2 Element Integration Batch Evaluation",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["variational_formulation_archive", "interpretation_report"],
        evidence_assets: &[HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET, "assembly_and_solver_cache_pack/assembly_solve_cache_pack", "multiphysics_regression_sample_pack/acceptance_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "avx2_element_integration_batch_evaluation",
        scope_summary: "internal validation-only hardware lane used to decide whether AVX2 batching delivers enough user-visible value to become a mainline promise",
    },
    HalaFemCapabilityContract {
        capability_id: "avx512_assembly_and_sparse_solver_evaluation",
        display_name: "AVX-512 Assembly And Sparse Solver Evaluation",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["variational_formulation_archive", "interpretation_report"],
        evidence_assets: &[HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET, "assembly_and_solver_cache_pack/assembly_solve_cache_pack", "multiphysics_regression_sample_pack/acceptance_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "avx512_assembly_and_sparse_solver_evaluation",
        scope_summary: "internal validation-only hardware lane used to decide whether AVX-512 assembly and sparse solve paths justify a mainline commitment",
    },
    HalaFemCapabilityContract {
        capability_id: "cuda_element_integration_and_postprocess_evaluation",
        display_name: "CUDA Element Integration And Postprocess Evaluation",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["discretization_strategy_and_solver_configuration"],
        required_objects: &["variational_formulation_archive", "interpretation_report"],
        evidence_assets: &[HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET, "pde_fem_result_object_pack/result_object_pack", "multiphysics_regression_sample_pack/acceptance_report"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "cuda_element_integration_and_postprocess_evaluation",
        scope_summary: "internal validation-only GPU lane used to decide whether CUDA integration and postprocess acceleration materially changes turnaround time for public workflows",
    },
    HalaFemCapabilityContract {
        capability_id: "external_bridge_exit_plan",
        display_name: "External Bridge Exit Plan",
        commitment: HalaFemCommitmentLevel::InternalValidation,
        stage: HalaFemStage::FoundationFreeze,
        public_entry: false,
        workflow_lanes: &["pde_modeling_and_weak_boundary_confirmation", "geometry_mesh_and_material_asset_loading", "discretization_strategy_and_solver_configuration"],
        required_objects: &["weak_form_object", "variational_formulation_archive", "constraint_record", "interpretation_report"],
        evidence_assets: &[HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET, HALA_FEM_TASK_SHEET_FILE_ASSET, "desktop_shell.workspace/variational_workspace_entry"],
        integration_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        promotion_rule_ref: "external_bridge_exit_plan",
        scope_summary: "internal validation-only bridge checklist used to retire temporary external runtime or format bridges before first usable promotion",
    },
];

pub const HALA_FEM_REGRESSION_SAMPLES: [HalaFemRegressionSampleContract; 2] = [
    HalaFemRegressionSampleContract {
        sample_id: "fem_variational_teaching_example",
        scenario: "weak_form_and_variational_framework_teaching_example",
        public_sample: true,
        result_asset_path: "pde_fem_result_object_pack/result_object_pack/teaching_example",
        cache_asset_path:
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
    },
    HalaFemRegressionSampleContract {
        sample_id: "fem_variational_research_patch_test",
        scenario: "mesh_and_element_management_research_reproduction",
        public_sample: true,
        result_asset_path: "pde_fem_result_object_pack/result_object_pack/research_reproduction",
        cache_asset_path:
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
    },
];

pub const HALA_FEM_RESULT_OBJECT_PACKS: [HalaFemResultObjectPack; 2] = [
    HalaFemResultObjectPack {
        pack_id: "result_object_pack.scalar_diffusion_teaching",
        sample_id: "fem_variational_teaching_example",
        primary_result_name: "temperature",
        result_shape: "25",
        result_preview: "0.0|0.24999999999999992|0.49999999999999983|0.7499999999999998",
        weak_form_object_id: "weak_form_object.scalar_diffusion_teaching",
        formulation_archive_id: "variational_formulation_archive.scalar_diffusion_teaching",
        constraint_record_ids: &[
            "constraint_record.scalar_diffusion.left_dirichlet",
            "constraint_record.scalar_diffusion.right_dirichlet",
            "constraint_record.scalar_diffusion.default_natural",
        ],
        interpretation_report_id: "interpretation_report.scalar_diffusion_teaching",
        workspace_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        asset_path: "pde_fem_result_object_pack/result_object_pack/teaching_example",
    },
    HalaFemResultObjectPack {
        pack_id: "result_object_pack.linear_elasticity_patch_test",
        sample_id: "fem_variational_research_patch_test",
        primary_result_name: "displacement",
        result_shape: "15x2",
        result_preview: "0.0,-0.0|5e-05,-0.0|0.0001,-0.0|0.00015000000000000001,-0.0",
        weak_form_object_id: "weak_form_object.linear_elasticity_patch_test",
        formulation_archive_id: "variational_formulation_archive.linear_elasticity_patch_test",
        constraint_record_ids: &[
            "constraint_record.linear_elasticity.boundary_u",
            "constraint_record.linear_elasticity.boundary_v",
        ],
        interpretation_report_id: "interpretation_report.linear_elasticity_patch_test",
        workspace_targets: &["desktop_shell.workspace", "task_scheduler", "project_space"],
        asset_path: "pde_fem_result_object_pack/result_object_pack/research_reproduction",
    },
];

pub const HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS: [HalaFemAssemblySolveCachePack; 2] = [
    HalaFemAssemblySolveCachePack {
        pack_id: "assembly_solve_cache_pack.scalar_diffusion_teaching",
        sample_id: "fem_variational_teaching_example",
        assembly_route: "python_dense_reference",
        hardware_lane: "python_dense_reference",
        solver_name: "numpy.linalg.solve",
        matrix_shape: "25x25",
        rhs_shape: "25",
        total_dof: 25,
        free_dof: 15,
        nnz_estimate: 105,
        estimated_peak_storage_bytes: 7320,
        solver_residual_ratio: 3.199209588347123e-16,
        reference_error_ratio: 2.214887977831648e-16,
        condition_estimate: 15.292525833950934,
        asset_path: "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
    },
    HalaFemAssemblySolveCachePack {
        pack_id: "assembly_solve_cache_pack.linear_elasticity_patch_test",
        sample_id: "fem_variational_research_patch_test",
        assembly_route: "python_dense_reference",
        hardware_lane: "python_dense_reference",
        solver_name: "numpy.linalg.solve",
        matrix_shape: "30x30",
        rhs_shape: "30",
        total_dof: 30,
        free_dof: 6,
        nnz_estimate: 264,
        estimated_peak_storage_bytes: 8016,
        solver_residual_ratio: 2.4439361696917575e-16,
        reference_error_ratio: 3.5160305227134565e-17,
        condition_estimate: 3.8909927946789438,
        asset_path:
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
    },
];

pub const HALA_FEM_ACCEPTANCE_GATE_EVALUATIONS: [HalaFemGateEvaluation; 8] = [
    HalaFemGateEvaluation {
        gate_id: "formal_object_coverage",
        dimension: "functional_completeness",
        metric_id: "formal_object_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        observed: 1.0,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "workflow_coverage",
        dimension: "functional_completeness",
        metric_id: "workflow_coverage_ratio",
        comparator: ">=",
        threshold: 1.0,
        observed: 1.0,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "public_task_sheet_coverage",
        dimension: "functional_completeness",
        metric_id: "public_task_sheet_ratio",
        comparator: ">=",
        threshold: 1.0,
        observed: 1.0,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "public_acceptance_case_pass",
        dimension: "functional_completeness",
        metric_id: "public_acceptance_case_pass_ratio",
        comparator: ">=",
        threshold: 1.0,
        observed: 1.0,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "solver_residual",
        dimension: "numerical_stability",
        metric_id: "solver_residual_ratio",
        comparator: "<=",
        threshold: 1.0e-9,
        observed: 3.199209588347123e-16,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "reference_error",
        dimension: "numerical_stability",
        metric_id: "reference_error_ratio",
        comparator: "<=",
        threshold: 1.0e-10,
        observed: 2.214887977831648e-16,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "condition_estimate",
        dimension: "numerical_stability",
        metric_id: "condition_estimate",
        comparator: "<=",
        threshold: 1.0e10,
        observed: 15.292525833950934,
        passed: true,
    },
    HalaFemGateEvaluation {
        gate_id: "peak_storage_bytes_per_dof",
        dimension: "performance_ceiling",
        metric_id: "peak_storage_bytes_per_dof",
        comparator: "<=",
        threshold: 32768.0,
        observed: 292.8,
        passed: true,
    },
];

pub const HALA_FEM_ACCEPTANCE_EVALUATIONS: [HalaFemAcceptanceEvaluation; 2] = [
    HalaFemAcceptanceEvaluation {
        case_id: "acceptance_case.fem_variational_teaching_example",
        sample_id: "fem_variational_teaching_example",
        result_pack_id: "result_object_pack.scalar_diffusion_teaching",
        cache_pack_id: "assembly_solve_cache_pack.scalar_diffusion_teaching",
        missing_objects: &[],
        formal_object_coverage_ratio: 1.0,
        workflow_coverage_ratio: 1.0,
        solver_residual_ratio: 3.199209588347123e-16,
        reference_error_ratio: 2.214887977831648e-16,
        condition_estimate: 15.292525833950934,
        peak_storage_bytes_per_dof: 292.8,
        passed: true,
    },
    HalaFemAcceptanceEvaluation {
        case_id: "acceptance_case.fem_variational_research_patch_test",
        sample_id: "fem_variational_research_patch_test",
        result_pack_id: "result_object_pack.linear_elasticity_patch_test",
        cache_pack_id: "assembly_solve_cache_pack.linear_elasticity_patch_test",
        missing_objects: &[],
        formal_object_coverage_ratio: 1.0,
        workflow_coverage_ratio: 1.0,
        solver_residual_ratio: 2.4439361696917575e-16,
        reference_error_ratio: 3.5160305227134565e-17,
        condition_estimate: 3.8909927946789438,
        peak_storage_bytes_per_dof: 267.2,
        passed: true,
    },
];

pub const HALA_FEM_WORKSPACE_ENTRY: HalaFemWorkspaceEntry = HalaFemWorkspaceEntry {
    entry_id: "workspace_entry.weak_form_variational_framework",
    asset_path: "desktop_shell.workspace/variational_workspace_entry",
    packet: HALA_FEM_FOUNDATION_PACKET,
    regression_samples: &[
        "fem_variational_teaching_example",
        "fem_variational_research_patch_test",
    ],
    acceptance_report_id: "acceptance_report.weak_form_variational_framework",
    integration_targets: &HALA_FEM_INTEGRATION_TARGETS,
};

const HALA_FEM_WEAK_FORM_EXECUTION_DIAGNOSTIC_TAGS_SCALAR_DIFFUSION: [&str; 4] = [
    "shared_runtime_error_model",
    "diagnostic_tag_reuse",
    "tensor_sparse_container_reuse",
    "weak_boundary_confirmation",
];

const HALA_FEM_WEAK_FORM_EXECUTION_DIAGNOSTIC_TAGS_LINEAR_ELASTICITY: [&str; 4] = [
    "shared_runtime_error_model",
    "diagnostic_tag_reuse",
    "tensor_sparse_container_reuse",
    "weak_boundary_confirmation",
];

const HALA_FEM_CONSTRAINT_DIAGNOSTIC_TAGS_DIRICHLET: [&str; 2] =
    ["shared_runtime_error_model", "boundary_confirmation"];

const HALA_FEM_CONSTRAINT_DIAGNOSTIC_TAGS_DEFAULT_NATURAL: [&str; 2] =
    ["shared_runtime_error_model", "weak_boundary_confirmation"];

const HALA_FEM_INTERPRETATION_SUMMARY_TAGS_SCALAR_DIFFUSION: [&str; 3] = [
    "teaching_example",
    "scalar_diffusion",
    "weak_form_frozen_object",
];

const HALA_FEM_INTERPRETATION_SUMMARY_TAGS_LINEAR_ELASTICITY: [&str; 3] = [
    "research_reproduction",
    "mesh_and_element_management",
    "linear_elasticity_patch_test",
];

pub const HALA_FEM_FOUNDATION_DOCUMENTS: [HalaFemFoundationDocument; 6] = [
    HalaFemFoundationDocument {
        document_id: "diagnostic_contract.weak_form_variational_framework",
        display_name: "Diagnostic Contract",
        category: "diagnostic_contract",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::PublicMainline,
        asset_path: HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_DIAGNOSTIC_CONTRACT_JSON,
    },
    HalaFemFoundationDocument {
        document_id: "performance_baseline.weak_form_variational_framework",
        display_name: "Performance Baseline",
        category: "performance_baseline",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::PublicMainline,
        asset_path: HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_PERFORMANCE_BASELINE_JSON,
    },
    HalaFemFoundationDocument {
        document_id: "public_workflow_guide.weak_form_variational_framework",
        display_name: "Public Workflow Guide",
        category: "public_workflow_guide",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::PublicMainline,
        asset_path: HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_PUBLIC_WORKFLOW_GUIDE_JSON,
    },
    HalaFemFoundationDocument {
        document_id: "reference_workflow_guide.weak_form_variational_framework",
        display_name: "Reference Workflow Guide",
        category: "reference_workflow_guide",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::InternalValidation,
        asset_path: HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_REFERENCE_WORKFLOW_GUIDE_JSON,
    },
    HalaFemFoundationDocument {
        document_id: "hardware_promotion_plan.weak_form_variational_framework",
        display_name: "Hardware Promotion Plan",
        category: "hardware_promotion_plan",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::InternalValidation,
        asset_path: HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_HARDWARE_PROMOTION_PLAN_JSON,
    },
    HalaFemFoundationDocument {
        document_id: "external_bridge_exit_plan.weak_form_variational_framework",
        display_name: "External Bridge Exit Plan",
        category: "external_bridge_exit_plan",
        stage: HalaFemStage::FoundationFreeze,
        commitment: HalaFemCommitmentLevel::InternalValidation,
        asset_path: HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        payload: HALA_FEM_VARIATIONAL_EXTERNAL_BRIDGE_EXIT_PLAN_JSON,
    },
];

pub const HALA_FEM_PUBLIC_WORKFLOW_ENTRIES: [HalaFemPublicWorkflowEntry; 2] = [
    HalaFemPublicWorkflowEntry {
        entry_id: "public_workflow_entry.task.fem.weak_form.teaching.001",
        target_stage: HalaFemStage::FirstUsable,
        task_sheet_entry: HALA_FEM_TASK_SHEET[0],
        acceptance_case: HALA_FEM_ACCEPTANCE_CASES[0],
        acceptance_evaluation: HALA_FEM_ACCEPTANCE_EVALUATIONS[0],
        regression_sample: HALA_FEM_REGRESSION_SAMPLES[0],
        result_object_pack: HALA_FEM_RESULT_OBJECT_PACKS[0],
        cache_pack: HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS[0],
        workspace_entry: HALA_FEM_WORKSPACE_ENTRY,
        execution_route: "python_dense_reference",
        bridge_free: true,
        ready_for_first_usable: true,
    },
    HalaFemPublicWorkflowEntry {
        entry_id: "public_workflow_entry.task.fem.mesh_research.001",
        target_stage: HalaFemStage::FirstUsable,
        task_sheet_entry: HALA_FEM_TASK_SHEET[1],
        acceptance_case: HALA_FEM_ACCEPTANCE_CASES[1],
        acceptance_evaluation: HALA_FEM_ACCEPTANCE_EVALUATIONS[1],
        regression_sample: HALA_FEM_REGRESSION_SAMPLES[1],
        result_object_pack: HALA_FEM_RESULT_OBJECT_PACKS[1],
        cache_pack: HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS[1],
        workspace_entry: HALA_FEM_WORKSPACE_ENTRY,
        execution_route: "python_dense_reference",
        bridge_free: true,
        ready_for_first_usable: true,
    },
];

pub const HALA_FEM_FORMAL_ASSET_DESCRIPTORS: [HalaFemFormalAssetDescriptor; 30] = [
    HalaFemFormalAssetDescriptor {
        asset_id: "foundation_manifest",
        kind: "foundation_manifest",
        storage: "json",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "task_sheet",
        kind: "task_sheet",
        storage: "jsonl",
        file_asset: HALA_FEM_TASK_SHEET_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "workspace_entry",
        kind: "workspace_entry",
        storage: "json",
        file_asset: HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        logical_asset: Some(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET),
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: Some("workspace_entry.weak_form_variational_framework"),
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "diagnostic_contract",
        kind: "diagnostic_contract",
        storage: "json",
        file_asset: HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "performance_baseline",
        kind: "performance_baseline",
        storage: "json",
        file_asset: HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "public_workflow_guide",
        kind: "public_workflow_guide",
        storage: "json",
        file_asset: HALA_FEM_PUBLIC_WORKFLOW_GUIDE_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "reference_workflow_guide",
        kind: "reference_workflow_guide",
        storage: "json",
        file_asset: HALA_FEM_REFERENCE_WORKFLOW_GUIDE_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::InternalValidation,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "hardware_promotion_plan",
        kind: "hardware_promotion_plan",
        storage: "json",
        file_asset: HALA_FEM_HARDWARE_PROMOTION_PLAN_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::InternalValidation,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "external_bridge_exit_plan",
        kind: "external_bridge_exit_plan",
        storage: "json",
        file_asset: HALA_FEM_EXTERNAL_BRIDGE_EXIT_PLAN_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::InternalValidation,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "first_usable_readiness_report",
        kind: "first_usable_readiness_report",
        storage: "json",
        file_asset: HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: Some("fem_first_usable_readiness_report"),
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "foundation_packet",
        kind: "foundation_packet",
        storage: "manifest_subobject",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "capability_contracts",
        kind: "capability_contract_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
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
            "stable_json_asset_import_export",
            "comsol_workflow_migration_reference",
            "ansys_mechanical_capability_threshold",
            "fenicsx_result_interpretation_threshold",
            "avx2_element_integration_batch_evaluation",
            "avx512_assembly_and_sparse_solver_evaluation",
            "cuda_element_integration_and_postprocess_evaluation",
            "external_bridge_exit_plan",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack",
        kind: "formal_asset_pack_bundle",
        storage: "manifest_bundle",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "pde_fem_result_object_pack/weak_form_object",
            "pde_fem_result_object_pack/constraint_record",
            "pde_fem_result_object_pack/interpretation_report",
            "pde_fem_result_object_pack/result_object_pack",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "assembly_and_solver_cache_pack",
        kind: "formal_asset_pack_bundle",
        storage: "manifest_bundle",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "assembly_and_solver_cache_pack/variational_formulation_archive",
            "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "multiphysics_regression_sample_pack",
        kind: "formal_asset_pack_bundle",
        storage: "manifest_bundle",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "multiphysics_regression_sample_pack/variational_sample_pack",
            "multiphysics_regression_sample_pack/acceptance_report",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/weak_form_object",
        kind: "weak_form_object_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "weak_form_object.scalar_diffusion_teaching",
            "weak_form_object.linear_elasticity_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "assembly_and_solver_cache_pack/variational_formulation_archive",
        kind: "variational_formulation_archive_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "variational_formulation_archive.scalar_diffusion_teaching",
            "variational_formulation_archive.linear_elasticity_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/constraint_record",
        kind: "constraint_record_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "constraint_record.scalar_diffusion.left_dirichlet",
            "constraint_record.scalar_diffusion.right_dirichlet",
            "constraint_record.scalar_diffusion.default_natural",
            "constraint_record.linear_elasticity.boundary_u",
            "constraint_record.linear_elasticity.boundary_v",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/interpretation_report",
        kind: "interpretation_report_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "interpretation_report.scalar_diffusion_teaching",
            "interpretation_report.linear_elasticity_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/result_object_pack",
        kind: "result_object_pack_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "fem_variational_teaching_example",
            "fem_variational_research_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "assembly_and_solver_cache_pack/assembly_solve_cache_pack",
        kind: "assembly_solve_cache_pack_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "fem_variational_teaching_example",
            "fem_variational_research_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "multiphysics_regression_sample_pack/variational_sample_pack",
        kind: "regression_sample_pack_collection",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[
            "fem_variational_teaching_example",
            "fem_variational_research_patch_test",
        ],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "multiphysics_regression_sample_pack/acceptance_report",
        kind: "acceptance_report",
        storage: "manifest_subobject",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: Some("acceptance_report.weak_form_variational_framework"),
        entry_id: None,
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
        kind: "workspace_entry",
        storage: "json",
        file_asset: HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: None,
        report_id: None,
        entry_id: Some("workspace_entry.weak_form_variational_framework"),
        public: None,
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "multiphysics_regression_sample_pack/variational_sample_pack/teaching_example",
        kind: "regression_sample_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_teaching_example"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/result_object_pack/teaching_example",
        kind: "result_object_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_teaching_example"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "assembly_and_solver_cache_pack/assembly_solve_cache_pack/teaching_example",
        kind: "assembly_solve_cache_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_teaching_example"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
    HalaFemFormalAssetDescriptor {
        asset_id:
            "multiphysics_regression_sample_pack/variational_sample_pack/research_reproduction",
        kind: "regression_sample_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_research_patch_test"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "pde_fem_result_object_pack/result_object_pack/research_reproduction",
        kind: "result_object_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_research_patch_test"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
    HalaFemFormalAssetDescriptor {
        asset_id: "assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction",
        kind: "assembly_solve_cache_pack",
        storage: "manifest_section",
        file_asset: HALA_FEM_FOUNDATION_MANIFEST_FILE_ASSET,
        logical_asset: None,
        members: &[],
        commitment: HalaFemCommitmentLevel::PublicMainline,
        sample_id: Some("fem_variational_research_patch_test"),
        report_id: None,
        entry_id: None,
        public: Some(true),
    },
];

pub const HALA_FEM_FOUNDATION_CONTRACTS: HalaFemFoundationContracts = HalaFemFoundationContracts {
    packet: HALA_FEM_FOUNDATION_PACKET,
    stage: HalaFemStage::FoundationFreeze,
    version_semantics: HALA_FEM_FOUNDATION_VERSION_SEMANTICS,
    public_capabilities: &HALA_FEM_PUBLIC_CAPABILITIES,
    internal_validation_capabilities: &HALA_FEM_INTERNAL_VALIDATION_CAPABILITIES,
    capability_contracts: &HALA_FEM_CAPABILITY_CONTRACTS,
    formal_objects: &HALA_FEM_FORMAL_OBJECTS,
    formal_asset_packs: &HALA_FEM_FORMAL_ASSET_PACKS,
    workflows: &HALA_FEM_WORKFLOWS,
    acceptance_gates: &HALA_FEM_ACCEPTANCE_GATES,
    task_sheet: &HALA_FEM_TASK_SHEET,
    acceptance_cases: &HALA_FEM_ACCEPTANCE_CASES,
    acceptance_report: HALA_FEM_ACCEPTANCE_REPORT,
    template_assets: &HALA_FEM_TEMPLATE_ASSETS,
    stage_deliverables: &HALA_FEM_STAGE_DELIVERABLES,
    external_bridges: &HALA_FEM_EXTERNAL_BRIDGES,
    capability_promotion_rules: &HALA_FEM_CAPABILITY_PROMOTION_RULES,
    shared_foundation_reuse_points: &HALA_FEM_SHARED_FOUNDATION_REUSE_POINTS,
    runtime_alignment: &HALA_FEM_RUNTIME_ALIGNMENT,
    integration_targets: &HALA_FEM_INTEGRATION_TARGETS,
    reference_profiles: &HALA_FEM_REFERENCE_PROFILES,
    hardware_lanes: &HALA_FEM_HARDWARE_LANES,
    regression_samples: &HALA_FEM_REGRESSION_SAMPLES,
    result_object_packs: &HALA_FEM_RESULT_OBJECT_PACKS,
    assembly_solve_cache_packs: &HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS,
    acceptance_gate_evaluations: &HALA_FEM_ACCEPTANCE_GATE_EVALUATIONS,
    acceptance_evaluations: &HALA_FEM_ACCEPTANCE_EVALUATIONS,
};

pub fn hala_fem_foundation_json() -> &'static str {
    HALA_FEM_VARIATIONAL_FOUNDATION_FREEZE_JSON
}
pub fn hala_fem_task_sheet_jsonl() -> &'static str {
    HALA_FEM_VARIATIONAL_TASK_SHEET_JSONL
}
pub fn hala_fem_workspace_entry_json() -> &'static str {
    HALA_FEM_VARIATIONAL_WORKSPACE_ENTRY_JSON
}
pub fn hala_fem_diagnostic_contract_json() -> &'static str {
    HALA_FEM_VARIATIONAL_DIAGNOSTIC_CONTRACT_JSON
}
pub fn hala_fem_performance_baseline_json() -> &'static str {
    HALA_FEM_VARIATIONAL_PERFORMANCE_BASELINE_JSON
}
pub fn hala_fem_public_workflow_guide_json() -> &'static str {
    HALA_FEM_VARIATIONAL_PUBLIC_WORKFLOW_GUIDE_JSON
}
pub fn hala_fem_reference_workflow_guide_json() -> &'static str {
    HALA_FEM_VARIATIONAL_REFERENCE_WORKFLOW_GUIDE_JSON
}
pub fn hala_fem_hardware_promotion_plan_json() -> &'static str {
    HALA_FEM_VARIATIONAL_HARDWARE_PROMOTION_PLAN_JSON
}
pub fn hala_fem_external_bridge_exit_plan_json() -> &'static str {
    HALA_FEM_VARIATIONAL_EXTERNAL_BRIDGE_EXIT_PLAN_JSON
}
pub fn hala_fem_first_usable_readiness_json() -> &'static str {
    HALA_FEM_VARIATIONAL_FIRST_USABLE_READINESS_JSON
}
pub fn hala_fem_public_capabilities() -> &'static [&'static str] {
    &HALA_FEM_PUBLIC_CAPABILITIES
}
pub fn hala_fem_internal_validation_capabilities() -> &'static [&'static str] {
    &HALA_FEM_INTERNAL_VALIDATION_CAPABILITIES
}
pub fn hala_fem_capability_contracts() -> &'static [HalaFemCapabilityContract] {
    &HALA_FEM_CAPABILITY_CONTRACTS
}
pub fn hala_fem_runtime_alignment() -> &'static [&'static str] {
    &HALA_FEM_RUNTIME_ALIGNMENT
}
pub fn hala_fem_shared_foundation_reuse_points() -> &'static [HalaFemSharedFoundationReusePoint] {
    &HALA_FEM_SHARED_FOUNDATION_REUSE_POINTS
}
pub fn hala_fem_integration_targets() -> &'static [&'static str] {
    &HALA_FEM_INTEGRATION_TARGETS
}
pub fn hala_fem_reference_profiles() -> &'static [&'static str] {
    &HALA_FEM_REFERENCE_PROFILES
}
pub fn hala_fem_hardware_lanes() -> &'static [&'static str] {
    &HALA_FEM_HARDWARE_LANES
}
pub fn hala_fem_formal_asset_descriptors() -> &'static [HalaFemFormalAssetDescriptor] {
    &HALA_FEM_FORMAL_ASSET_DESCRIPTORS
}
pub fn hala_fem_formal_asset_descriptor_find(
    asset_id_or_path: &str,
) -> Option<&'static HalaFemFormalAssetDescriptor> {
    let key = asset_id_or_path.trim();
    if key.is_empty() {
        return None;
    }
    HALA_FEM_FORMAL_ASSET_DESCRIPTORS
        .iter()
        .find(|item| hala_fem_formal_asset_descriptor_matches(item, key))
}
pub fn hala_fem_formal_file_assets() -> &'static [HalaFemFormalAssetDescriptor] {
    const HALA_FEM_FORMAL_FILE_ASSET_COUNT: usize = 10;
    &HALA_FEM_FORMAL_ASSET_DESCRIPTORS[..HALA_FEM_FORMAL_FILE_ASSET_COUNT]
}
pub fn hala_fem_formal_file_asset_find(
    asset_id_or_path: &str,
) -> Option<&'static HalaFemFormalAssetDescriptor> {
    let key = asset_id_or_path.trim();
    if key.is_empty() {
        return None;
    }
    hala_fem_formal_file_assets()
        .iter()
        .find(|item| hala_fem_formal_asset_descriptor_matches(item, key))
}
pub fn hala_fem_formal_file_asset(asset_id_or_path: &str) -> Option<&'static str> {
    let descriptor = hala_fem_formal_file_asset_find(asset_id_or_path)?;
    hala_fem_formal_file_asset_payload(descriptor.asset_id)
}
pub fn hala_fem_list_formal_assets() -> Vec<&'static str> {
    let mut assets = BTreeSet::new();
    for descriptor in hala_fem_formal_asset_descriptors() {
        assets.insert(descriptor.asset_id);
        assets.insert(descriptor.file_asset);
        assets.insert(hala_fem_relative_file_asset_path(descriptor.file_asset));
        assets.insert(hala_fem_path_basename(descriptor.file_asset));
        if let Some(logical_asset) = descriptor.logical_asset {
            assets.insert(logical_asset);
        }
    }
    assets.into_iter().collect()
}
pub fn hala_fem_formal_object_find(object_id: &str) -> Option<&'static HalaFemFormalObject> {
    HALA_FEM_FORMAL_OBJECTS
        .iter()
        .find(|item| item.object_id == object_id)
}
pub fn hala_fem_formal_asset_pack_find(pack_id: &str) -> Option<&'static HalaFemFormalAssetPack> {
    HALA_FEM_FORMAL_ASSET_PACKS
        .iter()
        .find(|item| item.pack_id == pack_id)
}
pub fn hala_fem_workflow_find(workflow_id: &str) -> Option<&'static HalaFemWorkflowContract> {
    HALA_FEM_WORKFLOWS
        .iter()
        .find(|item| item.workflow_id == workflow_id)
}
pub fn hala_fem_acceptance_gate_find(gate_id: &str) -> Option<&'static HalaFemAcceptanceGate> {
    HALA_FEM_ACCEPTANCE_GATES
        .iter()
        .find(|item| item.gate_id == gate_id)
}
pub fn hala_fem_task_sheet_find(task_id: &str) -> Option<&'static HalaFemTaskSheetEntry> {
    HALA_FEM_TASK_SHEET
        .iter()
        .find(|item| item.task_id == task_id)
}
pub fn hala_fem_acceptance_case_find(case_id: &str) -> Option<&'static HalaFemAcceptanceCase> {
    HALA_FEM_ACCEPTANCE_CASES
        .iter()
        .find(|item| item.case_id == case_id)
}
pub fn hala_fem_template_asset_find(template_id: &str) -> Option<&'static HalaFemTemplateAsset> {
    HALA_FEM_TEMPLATE_ASSETS
        .iter()
        .find(|item| item.template_id == template_id)
}
pub fn hala_fem_stage_deliverable_find(
    deliverable_id: &str,
) -> Option<&'static HalaFemStageDeliverable> {
    HALA_FEM_STAGE_DELIVERABLES
        .iter()
        .find(|item| item.deliverable_id == deliverable_id)
}
fn hala_fem_stage_deliverable_asset_descriptor_resolve<'a>(
    deliverable: &HalaFemStageDeliverable,
    descriptors: &'a [HalaFemFormalAssetDescriptor],
) -> Option<&'a HalaFemFormalAssetDescriptor> {
    let asset_path = deliverable.asset_path.trim();
    if asset_path.is_empty() {
        return None;
    }
    if let Some(descriptor) = descriptors.iter().find(|item| item.asset_id == asset_path) {
        return Some(descriptor);
    }
    descriptors
        .iter()
        .find(|item| hala_fem_formal_asset_descriptor_matches(item, asset_path))
}
pub fn hala_fem_stage_deliverable_asset_descriptor_find(
    deliverable_id: &str,
) -> Option<&'static HalaFemFormalAssetDescriptor> {
    let deliverable = hala_fem_stage_deliverable_find(deliverable_id)?;
    hala_fem_stage_deliverable_asset_descriptor_resolve(
        deliverable,
        &HALA_FEM_FORMAL_ASSET_DESCRIPTORS,
    )
}
pub fn hala_fem_external_bridge_find(bridge_id: &str) -> Option<&'static HalaFemExternalBridge> {
    HALA_FEM_EXTERNAL_BRIDGES
        .iter()
        .find(|item| item.bridge_id == bridge_id)
}
pub fn hala_fem_capability_promotion_rule_find(
    capability_id: &str,
) -> Option<&'static HalaFemCapabilityPromotionRule> {
    HALA_FEM_CAPABILITY_PROMOTION_RULES
        .iter()
        .find(|item| item.capability_id == capability_id)
}
pub fn hala_fem_capability_contract_find(
    capability_id: &str,
) -> Option<&'static HalaFemCapabilityContract> {
    HALA_FEM_CAPABILITY_CONTRACTS
        .iter()
        .find(|item| item.capability_id == capability_id)
}
pub fn hala_fem_shared_foundation_reuse_point_find(
    reuse_id: &str,
) -> Option<&'static HalaFemSharedFoundationReusePoint> {
    HALA_FEM_SHARED_FOUNDATION_REUSE_POINTS
        .iter()
        .find(|item| item.reuse_id == reuse_id)
}
pub fn hala_fem_regression_sample_find(
    sample_id: &str,
) -> Option<&'static HalaFemRegressionSampleContract> {
    HALA_FEM_REGRESSION_SAMPLES
        .iter()
        .find(|item| item.sample_id == sample_id)
}
pub fn hala_fem_result_object_pack_find(
    sample_or_pack_id: &str,
) -> Option<&'static HalaFemResultObjectPack> {
    HALA_FEM_RESULT_OBJECT_PACKS
        .iter()
        .find(|item| item.sample_id == sample_or_pack_id || item.pack_id == sample_or_pack_id)
}
pub fn hala_fem_result_object_packs() -> &'static [HalaFemResultObjectPack] {
    &HALA_FEM_RESULT_OBJECT_PACKS
}
pub fn hala_fem_assembly_solve_cache_pack_find(
    sample_or_pack_id: &str,
) -> Option<&'static HalaFemAssemblySolveCachePack> {
    HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS
        .iter()
        .find(|item| item.sample_id == sample_or_pack_id || item.pack_id == sample_or_pack_id)
}
pub fn hala_fem_assembly_solve_cache_packs() -> &'static [HalaFemAssemblySolveCachePack] {
    &HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS
}
pub fn hala_fem_acceptance_gate_evaluation_find(
    gate_id: &str,
) -> Option<&'static HalaFemGateEvaluation> {
    HALA_FEM_ACCEPTANCE_GATE_EVALUATIONS
        .iter()
        .find(|item| item.gate_id == gate_id)
}
pub fn hala_fem_acceptance_gate_evaluations() -> &'static [HalaFemGateEvaluation] {
    &HALA_FEM_ACCEPTANCE_GATE_EVALUATIONS
}
pub fn hala_fem_acceptance_evaluation_find(
    case_id: &str,
) -> Option<&'static HalaFemAcceptanceEvaluation> {
    HALA_FEM_ACCEPTANCE_EVALUATIONS
        .iter()
        .find(|item| item.case_id == case_id)
}
pub fn hala_fem_acceptance_evaluations() -> &'static [HalaFemAcceptanceEvaluation] {
    &HALA_FEM_ACCEPTANCE_EVALUATIONS
}
pub fn hala_fem_task_sheet() -> &'static [HalaFemTaskSheetEntry] {
    &HALA_FEM_TASK_SHEET
}
pub fn hala_fem_acceptance_cases() -> &'static [HalaFemAcceptanceCase] {
    &HALA_FEM_ACCEPTANCE_CASES
}
pub fn hala_fem_acceptance_report() -> &'static HalaFemAcceptanceReport {
    &HALA_FEM_ACCEPTANCE_REPORT
}
pub fn hala_fem_foundation_contracts() -> &'static HalaFemFoundationContracts {
    &HALA_FEM_FOUNDATION_CONTRACTS
}
pub fn hala_fem_foundation_freeze_ready() -> bool {
    HALA_FEM_ACCEPTANCE_REPORT.passed
}
pub fn hala_fem_acceptance_gate_observed_value(gate_id: &str) -> Option<f64> {
    let gate = hala_fem_acceptance_gate_find(gate_id)?;
    match gate.metric_id {
        "formal_object_coverage_ratio" => {
            Some(HALA_FEM_ACCEPTANCE_REPORT.formal_object_coverage_ratio)
        }
        "workflow_coverage_ratio" => Some(HALA_FEM_ACCEPTANCE_REPORT.workflow_coverage_ratio),
        "public_task_sheet_ratio" => Some(HALA_FEM_ACCEPTANCE_REPORT.public_task_sheet_ratio),
        "public_acceptance_case_pass_ratio" => {
            Some(HALA_FEM_ACCEPTANCE_REPORT.public_acceptance_case_pass_ratio)
        }
        "solver_residual_ratio" => Some(HALA_FEM_ACCEPTANCE_REPORT.solver_residual_ratio),
        "reference_error_ratio" => Some(HALA_FEM_ACCEPTANCE_REPORT.reference_error_ratio),
        "condition_estimate" => Some(HALA_FEM_ACCEPTANCE_REPORT.condition_estimate),
        "peak_storage_bytes_per_dof" => Some(HALA_FEM_ACCEPTANCE_REPORT.peak_storage_bytes_per_dof),
        _ => None,
    }
}
pub fn hala_fem_acceptance_gate_passes(gate_id: &str) -> Option<bool> {
    let gate = hala_fem_acceptance_gate_find(gate_id)?;
    let observed = hala_fem_acceptance_gate_observed_value(gate_id)?;
    Some(match gate.comparator {
        ">=" => observed >= gate.threshold,
        "<=" => observed <= gate.threshold,
        _ => false,
    })
}

fn hala_fem_relative_file_asset_path(file_asset: &'static str) -> &'static str {
    file_asset
        .strip_prefix("rsrc/hala-fem/")
        .unwrap_or(file_asset)
}

fn hala_fem_path_basename(path: &str) -> &str {
    Path::new(path)
        .file_name()
        .and_then(|item| item.to_str())
        .unwrap_or(path)
}

fn hala_fem_stage_name(stage: HalaFemStage) -> &'static str {
    match stage {
        HalaFemStage::FoundationFreeze => "foundation_freeze",
        HalaFemStage::FirstUsable => "first_usable",
        HalaFemStage::CrossModule => "cross_module",
        HalaFemStage::PerformanceClosure => "performance_closure",
    }
}

fn hala_fem_trimmed_identifier(identifier: &str) -> Option<String> {
    let key = identifier.trim().replace('\\', "/");
    if key.is_empty() {
        None
    } else {
        Some(key)
    }
}

fn hala_fem_formal_asset_descriptor_matches(
    descriptor: &HalaFemFormalAssetDescriptor,
    key: &str,
) -> bool {
    if descriptor.asset_id == key
        || descriptor.file_asset == key
        || descriptor.logical_asset == Some(key)
        || hala_fem_relative_file_asset_path(descriptor.file_asset) == key
    {
        return true;
    }

    Path::new(descriptor.file_asset)
        .file_name()
        .and_then(|item| item.to_str())
        == Some(key)
}

fn hala_fem_output_asset_root(root: Option<&Path>) -> PathBuf {
    match root {
        Some(path) if path.join("assets").is_dir() && path.join("workspace_entry").is_dir() => {
            path.to_path_buf()
        }
        Some(path) => path.join("rsrc").join("hala-fem"),
        None => PathBuf::from(env!("CARGO_MANIFEST_DIR")),
    }
}

fn hala_fem_resolve_output_formal_file_asset_path(
    descriptor: &HalaFemFormalAssetDescriptor,
    root: Option<&Path>,
) -> PathBuf {
    hala_fem_output_asset_root(root).join(hala_fem_relative_file_asset_path(descriptor.file_asset))
}

fn hala_fem_skip_utf8_bom(text: &str) -> &str {
    text.strip_prefix('\u{feff}').unwrap_or(text)
}

fn hala_fem_next_canonical_json_char(
    chars: &mut std::str::Chars<'_>,
    in_string: &mut bool,
    escaped: &mut bool,
) -> Option<char> {
    while let Some(ch) = chars.next() {
        if !*in_string {
            if ch.is_whitespace() {
                continue;
            }
            if ch == '"' {
                *in_string = true;
                *escaped = false;
            }
            return Some(ch);
        }
        if *escaped {
            *escaped = false;
            return Some(ch);
        }
        if ch == '\\' {
            *escaped = true;
        } else if ch == '"' {
            *in_string = false;
        }
        return Some(ch);
    }
    None
}

// Accept equivalent JSON/JSONL payloads that only differ by BOM or
// whitespace outside string literals so Windows line endings round-trip cleanly.
fn hala_fem_json_text_equivalent(expected: &str, observed: &str) -> bool {
    let mut expected_chars = hala_fem_skip_utf8_bom(expected).chars();
    let mut observed_chars = hala_fem_skip_utf8_bom(observed).chars();
    let mut expected_in_string = false;
    let mut observed_in_string = false;
    let mut expected_escaped = false;
    let mut observed_escaped = false;

    loop {
        let expected_char = hala_fem_next_canonical_json_char(
            &mut expected_chars,
            &mut expected_in_string,
            &mut expected_escaped,
        );
        let observed_char = hala_fem_next_canonical_json_char(
            &mut observed_chars,
            &mut observed_in_string,
            &mut observed_escaped,
        );

        match (expected_char, observed_char) {
            (Some(lhs), Some(rhs)) if lhs == rhs => {}
            (None, None) => {
                return !expected_in_string
                    && !observed_in_string
                    && !expected_escaped
                    && !observed_escaped;
            }
            _ => return false,
        }
    }
}

fn hala_fem_formal_file_asset_payload(asset_id: &str) -> Option<&'static str> {
    match asset_id {
        "foundation_manifest" => Some(HALA_FEM_VARIATIONAL_FOUNDATION_FREEZE_JSON),
        "task_sheet" => Some(HALA_FEM_VARIATIONAL_TASK_SHEET_JSONL),
        "workspace_entry" => Some(HALA_FEM_VARIATIONAL_WORKSPACE_ENTRY_JSON),
        "diagnostic_contract" => Some(HALA_FEM_VARIATIONAL_DIAGNOSTIC_CONTRACT_JSON),
        "performance_baseline" => Some(HALA_FEM_VARIATIONAL_PERFORMANCE_BASELINE_JSON),
        "public_workflow_guide" => Some(HALA_FEM_VARIATIONAL_PUBLIC_WORKFLOW_GUIDE_JSON),
        "reference_workflow_guide" => Some(HALA_FEM_VARIATIONAL_REFERENCE_WORKFLOW_GUIDE_JSON),
        "hardware_promotion_plan" => Some(HALA_FEM_VARIATIONAL_HARDWARE_PROMOTION_PLAN_JSON),
        "external_bridge_exit_plan" => Some(HALA_FEM_VARIATIONAL_EXTERNAL_BRIDGE_EXIT_PLAN_JSON),
        "first_usable_readiness_report" => Some(HALA_FEM_VARIATIONAL_FIRST_USABLE_READINESS_JSON),
        _ => None,
    }
}

fn hala_fem_resolve_existing_formal_file_asset_path(
    descriptor: &HalaFemFormalAssetDescriptor,
    root: Option<&Path>,
) -> io::Result<PathBuf> {
    let relative_path = Path::new(hala_fem_relative_file_asset_path(descriptor.file_asset));

    if let Some(base) = root {
        let repo_candidate = base.join(descriptor.file_asset);
        if repo_candidate.is_file() {
            return Ok(repo_candidate);
        }

        let relative_candidate = base.join(relative_path);
        if relative_candidate.is_file() {
            return Ok(relative_candidate);
        }
    }

    let repo_candidate = PathBuf::from(descriptor.file_asset);
    if repo_candidate.is_file() {
        return Ok(repo_candidate);
    }

    let relative_candidate = relative_path.to_path_buf();
    if relative_candidate.is_file() {
        return Ok(relative_candidate);
    }

    let manifest_root_candidate = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join(relative_path);
    if manifest_root_candidate.is_file() {
        return Ok(manifest_root_candidate);
    }

    Err(io::Error::new(
        io::ErrorKind::NotFound,
        format!(
            "unable to locate FEM formal file asset {:?}",
            descriptor.file_asset
        ),
    ))
}

pub fn hala_fem_formal_file_asset_read(
    asset_id_or_path: &str,
    root: Option<&Path>,
) -> io::Result<String> {
    let descriptor = hala_fem_formal_file_asset_find(asset_id_or_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM formal file asset {asset_id_or_path:?}"),
        )
    })?;
    let resolved_path = hala_fem_resolve_existing_formal_file_asset_path(descriptor, root)?;
    fs::read_to_string(&resolved_path).map_err(|error| {
        io::Error::new(
            error.kind(),
            format!(
                "failed to read FEM formal file asset {:?} from {:?}: {}",
                descriptor.asset_id, resolved_path, error
            ),
        )
    })
}

fn hala_fem_validate_formal_file_asset_payload(
    descriptor: &HalaFemFormalAssetDescriptor,
    payload: &str,
) -> io::Result<()> {
    let expected_payload =
        hala_fem_formal_file_asset_payload(descriptor.asset_id).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                format!(
                    "missing bundled FEM formal file-asset payload: {}",
                    descriptor.asset_id
                ),
            )
        })?;
    if payload == expected_payload || hala_fem_json_text_equivalent(expected_payload, payload) {
        return Ok(());
    }
    Err(io::Error::new(
        io::ErrorKind::InvalidData,
        format!(
            "FEM formal file asset {:?} does not match the frozen foundation payload",
            descriptor.asset_id
        ),
    ))
}

pub fn hala_fem_formal_file_asset_write(
    asset_id_or_path: &str,
    root: Option<&Path>,
) -> io::Result<PathBuf> {
    let descriptor = hala_fem_formal_file_asset_find(asset_id_or_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM formal file asset {asset_id_or_path:?}"),
        )
    })?;
    let payload = hala_fem_formal_file_asset_payload(descriptor.asset_id).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!(
                "missing bundled FEM formal file-asset payload: {}",
                descriptor.asset_id
            ),
        )
    })?;
    let output_path = hala_fem_resolve_output_formal_file_asset_path(descriptor, root);
    if let Some(parent) = output_path.parent() {
        fs::create_dir_all(parent)?;
    }
    fs::write(&output_path, payload)?;
    Ok(output_path)
}

pub fn hala_fem_formal_file_asset_validate(
    asset_id_or_path: &str,
    root: Option<&Path>,
) -> io::Result<()> {
    let descriptor = hala_fem_formal_file_asset_find(asset_id_or_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM formal file asset {asset_id_or_path:?}"),
        )
    })?;
    let payload = hala_fem_formal_file_asset_read(asset_id_or_path, root)?;
    hala_fem_validate_formal_file_asset_payload(descriptor, &payload)
}

pub fn hala_fem_foundation_asset_status(
    asset_id_or_path: &str,
    root: Option<&Path>,
) -> io::Result<HalaFemFoundationAssetStatus> {
    let descriptor = hala_fem_formal_file_asset_find(asset_id_or_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM formal file asset {asset_id_or_path:?}"),
        )
    })?;
    let output_path = hala_fem_resolve_output_formal_file_asset_path(descriptor, root);
    let exists = output_path.is_file();
    let resolved_path = if exists {
        fs::canonicalize(&output_path).unwrap_or_else(|_| output_path.clone())
    } else {
        output_path
    };
    let in_sync = exists && hala_fem_formal_file_asset_validate(descriptor.asset_id, root).is_ok();

    Ok(HalaFemFoundationAssetStatus {
        asset_path: descriptor.file_asset,
        resolved_path,
        exists,
        in_sync,
    })
}

pub fn hala_fem_foundation_asset_statuses(
    root: Option<&Path>,
) -> io::Result<Vec<HalaFemFoundationAssetStatus>> {
    let mut statuses = Vec::with_capacity(hala_fem_formal_file_assets().len());

    for descriptor in hala_fem_formal_file_assets() {
        statuses.push(hala_fem_foundation_asset_status(descriptor.asset_id, root)?);
    }

    Ok(statuses)
}

pub fn hala_fem_foundation_assets_in_sync(root: Option<&Path>) -> io::Result<bool> {
    for status in hala_fem_foundation_asset_statuses(root)? {
        if !status.exists || !status.in_sync {
            return Ok(false);
        }
    }

    Ok(true)
}

pub fn hala_fem_validate_formal_asset(
    asset_id_or_path: &str,
    root: Option<&Path>,
) -> io::Result<()> {
    let descriptor = hala_fem_formal_asset_descriptor_find(asset_id_or_path).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM formal asset {asset_id_or_path:?}"),
        )
    })?;
    let backing_descriptor =
        hala_fem_formal_file_asset_find(descriptor.file_asset).ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                format!(
                    "missing bundled FEM backing file asset for formal asset {:?}",
                    descriptor.asset_id
                ),
            )
        })?;
    hala_fem_formal_file_asset_validate(backing_descriptor.asset_id, root)
}

fn hala_fem_public_workflow_entry_matches(
    entry: &HalaFemPublicWorkflowEntry,
    identifier: &str,
) -> bool {
    identifier == entry.entry_id
        || identifier == entry.task_sheet_entry.task_id
        || identifier == entry.acceptance_case.case_id
        || identifier == entry.regression_sample.sample_id
        || identifier == entry.result_object_pack.pack_id
        || identifier == entry.result_object_pack.sample_id
        || identifier == entry.result_object_pack.asset_path
        || identifier == entry.cache_pack.pack_id
        || identifier == entry.cache_pack.sample_id
        || identifier == entry.cache_pack.asset_path
}

fn hala_fem_push_unique_diagnostic_tag(diagnostic_tags: &mut Vec<&'static str>, tag: &'static str) {
    if !tag.is_empty() && !diagnostic_tags.contains(&tag) {
        diagnostic_tags.push(tag);
    }
}

fn hala_fem_extend_unique_diagnostic_tags(
    diagnostic_tags: &mut Vec<&'static str>,
    tags: &'static [&'static str],
) {
    for &tag in tags {
        hala_fem_push_unique_diagnostic_tag(diagnostic_tags, tag);
    }
}

fn hala_fem_weak_form_execution_diagnostic_tags(
    weak_form_object_id: &str,
) -> &'static [&'static str] {
    match weak_form_object_id {
        "weak_form_object.scalar_diffusion_teaching" => {
            &HALA_FEM_WEAK_FORM_EXECUTION_DIAGNOSTIC_TAGS_SCALAR_DIFFUSION
        }
        "weak_form_object.linear_elasticity_patch_test" => {
            &HALA_FEM_WEAK_FORM_EXECUTION_DIAGNOSTIC_TAGS_LINEAR_ELASTICITY
        }
        _ => &[],
    }
}

fn hala_fem_constraint_execution_diagnostic_tags(
    constraint_record_id: &str,
) -> &'static [&'static str] {
    match constraint_record_id {
        "constraint_record.scalar_diffusion.left_dirichlet"
        | "constraint_record.scalar_diffusion.right_dirichlet"
        | "constraint_record.linear_elasticity.boundary_u"
        | "constraint_record.linear_elasticity.boundary_v" => {
            &HALA_FEM_CONSTRAINT_DIAGNOSTIC_TAGS_DIRICHLET
        }
        "constraint_record.scalar_diffusion.default_natural" => {
            &HALA_FEM_CONSTRAINT_DIAGNOSTIC_TAGS_DEFAULT_NATURAL
        }
        _ => &[],
    }
}

fn hala_fem_interpretation_summary_tags(report_id: &str) -> &'static [&'static str] {
    match report_id {
        "interpretation_report.scalar_diffusion_teaching" => {
            &HALA_FEM_INTERPRETATION_SUMMARY_TAGS_SCALAR_DIFFUSION
        }
        "interpretation_report.linear_elasticity_patch_test" => {
            &HALA_FEM_INTERPRETATION_SUMMARY_TAGS_LINEAR_ELASTICITY
        }
        _ => &[],
    }
}

fn hala_fem_public_workflow_run_diagnostic_tags(
    workflow_entry: &HalaFemPublicWorkflowEntry,
    write_foundation_assets: bool,
) -> Vec<&'static str> {
    let mut diagnostic_tags = Vec::with_capacity(16);

    hala_fem_extend_unique_diagnostic_tags(
        &mut diagnostic_tags,
        hala_fem_weak_form_execution_diagnostic_tags(
            workflow_entry.result_object_pack.weak_form_object_id,
        ),
    );
    for &constraint_record_id in workflow_entry.result_object_pack.constraint_record_ids {
        hala_fem_extend_unique_diagnostic_tags(
            &mut diagnostic_tags,
            hala_fem_constraint_execution_diagnostic_tags(constraint_record_id),
        );
    }
    hala_fem_extend_unique_diagnostic_tags(
        &mut diagnostic_tags,
        hala_fem_interpretation_summary_tags(
            workflow_entry.result_object_pack.interpretation_report_id,
        ),
    );

    if workflow_entry.regression_sample.public_sample {
        hala_fem_push_unique_diagnostic_tag(&mut diagnostic_tags, "public_sample");
    }
    if workflow_entry.acceptance_evaluation.passed {
        hala_fem_push_unique_diagnostic_tag(&mut diagnostic_tags, "acceptance_passed");
    }
    if workflow_entry.bridge_free {
        hala_fem_push_unique_diagnostic_tag(&mut diagnostic_tags, "bridge_free_route");
    }
    if workflow_entry.ready_for_first_usable {
        hala_fem_push_unique_diagnostic_tag(&mut diagnostic_tags, "first_usable_ready");
    }
    if write_foundation_assets {
        hala_fem_push_unique_diagnostic_tag(&mut diagnostic_tags, "foundation_assets_materialized");
    }

    diagnostic_tags
}

pub fn hala_fem_write_foundation_assets(root: Option<&Path>) -> io::Result<Vec<PathBuf>> {
    let mut written = Vec::with_capacity(hala_fem_formal_file_assets().len());

    for descriptor in hala_fem_formal_file_assets() {
        written.push(hala_fem_formal_file_asset_write(descriptor.asset_id, root)?);
    }

    Ok(written)
}

pub fn hala_fem_load_foundation_manifest(
    root: Option<&Path>,
) -> io::Result<&'static HalaFemFoundationContracts> {
    hala_fem_formal_file_asset_validate(HALA_FEM_FOUNDATION_MANIFEST_ASSET, root)?;
    Ok(hala_fem_foundation_contracts())
}

pub fn hala_fem_load_task_sheet(
    root: Option<&Path>,
) -> io::Result<&'static [HalaFemTaskSheetEntry]> {
    hala_fem_formal_file_asset_validate(HALA_FEM_TASK_SHEET_ASSET, root)?;
    Ok(&HALA_FEM_TASK_SHEET)
}

pub fn hala_fem_load_workspace_entry(root: Option<&Path>) -> io::Result<HalaFemWorkspaceEntry> {
    hala_fem_formal_file_asset_validate(HALA_FEM_WORKSPACE_ENTRY_ASSET, root)?;
    Ok(hala_fem_workspace_entry())
}

pub fn hala_fem_workspace_entry() -> HalaFemWorkspaceEntry {
    HALA_FEM_WORKSPACE_ENTRY
}

pub fn hala_fem_workspace_entries() -> [HalaFemWorkspaceEntry; 1] {
    [hala_fem_workspace_entry()]
}

pub fn hala_fem_workspace_entry_find(identifier: &str) -> Option<HalaFemWorkspaceEntry> {
    let key = hala_fem_trimmed_identifier(identifier)?;
    let entry = hala_fem_workspace_entry();
    let descriptor = hala_fem_formal_asset_descriptor_find(&key);
    if key == entry.entry_id {
        return Some(entry);
    }
    if let Some(item) = descriptor {
        if item.kind == "workspace_entry" || item.entry_id == Some(entry.entry_id) {
            return Some(entry);
        }
    }
    None
}

pub fn hala_fem_foundation_documents() -> &'static [HalaFemFoundationDocument] {
    &HALA_FEM_FOUNDATION_DOCUMENTS
}

pub fn hala_fem_foundation_document_find(identifier: &str) -> Option<HalaFemFoundationDocument> {
    let key = hala_fem_trimmed_identifier(identifier)?;
    hala_fem_foundation_documents()
        .iter()
        .copied()
        .find(|document| {
            key == document.document_id
                || key == document.category
                || key == document.asset_path
                || Path::new(document.asset_path)
                    .file_name()
                    .and_then(|item| item.to_str())
                    == Some(key.as_str())
        })
}

pub fn hala_fem_load_foundation_document(
    identifier: &str,
    root: Option<&Path>,
) -> io::Result<HalaFemFoundationDocument> {
    let document = hala_fem_foundation_document_find(identifier).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM foundation document {identifier:?}"),
        )
    })?;
    hala_fem_formal_file_asset_validate(document.category, root)?;
    Ok(document)
}

pub fn hala_fem_foundation_stage_bundle() -> HalaFemFoundationStageBundle {
    HalaFemFoundationStageBundle {
        bundle_id: HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID,
        stage: HalaFemStage::FoundationFreeze,
        foundation_packet: &HALA_FEM_FOUNDATION_CONTRACTS,
        stage_deliverables: &HALA_FEM_STAGE_DELIVERABLES,
        foundation_documents: &HALA_FEM_FOUNDATION_DOCUMENTS,
        task_sheet: &HALA_FEM_TASK_SHEET,
        regression_samples: &HALA_FEM_REGRESSION_SAMPLES,
        result_object_packs: &HALA_FEM_RESULT_OBJECT_PACKS,
        assembly_solve_cache_packs: &HALA_FEM_ASSEMBLY_SOLVE_CACHE_PACKS,
        acceptance_report: HALA_FEM_ACCEPTANCE_REPORT,
        workspace_entry: HALA_FEM_WORKSPACE_ENTRY,
        first_usable_readiness_report: hala_fem_first_usable_readiness_report(),
        formal_file_assets: hala_fem_formal_file_assets(),
    }
}

pub fn hala_fem_foundation_stage_bundles() -> [HalaFemFoundationStageBundle; 1] {
    [hala_fem_foundation_stage_bundle()]
}

pub fn hala_fem_foundation_stage_bundle_find(
    identifier: &str,
) -> Option<HalaFemFoundationStageBundle> {
    let key = hala_fem_trimmed_identifier(identifier)?;
    let bundle = hala_fem_foundation_stage_bundle();
    let key_matches = key == bundle.bundle_id
        || key == hala_fem_stage_name(bundle.stage)
        || key == bundle.foundation_packet.packet
        || key == bundle.acceptance_report.report_id
        || key == bundle.acceptance_report.asset_path
        || key == "workspace_entry"
        || key == bundle.workspace_entry.entry_id
        || key == bundle.workspace_entry.asset_path
        || key == HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
        || key == HALA_FEM_WORKSPACE_ENTRY_ASSET
        || key == "first_usable_readiness_report"
        || key == bundle.first_usable_readiness_report.report_id
        || key == HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET
        || key == HALA_FEM_FIRST_USABLE_READINESS_ASSET
        || Path::new(bundle.workspace_entry.asset_path)
            .file_name()
            .and_then(|item| item.to_str())
            == Some(key.as_str())
        || Path::new(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET)
            .file_name()
            .and_then(|item| item.to_str())
            == Some(key.as_str())
        || Path::new(HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET)
            .file_name()
            .and_then(|item| item.to_str())
            == Some(key.as_str());
    key_matches.then_some(bundle)
}

pub fn hala_fem_load_foundation_stage_bundle(
    identifier: &str,
    root: Option<&Path>,
) -> io::Result<HalaFemFoundationStageBundle> {
    let bundle = hala_fem_foundation_stage_bundle_find(identifier).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM foundation stage bundle {identifier:?}"),
        )
    })?;
    if root.is_some() {
        let _ = hala_fem_load_foundation_manifest(root)?;
        let _ = hala_fem_load_task_sheet(root)?;
        let _ = hala_fem_load_workspace_entry(root)?;
        for document in bundle.foundation_documents {
            let _ = hala_fem_load_foundation_document(document.document_id, root)?;
        }
        let _ = hala_fem_load_first_usable_readiness_report(
            bundle.first_usable_readiness_report.report_id,
            root,
        )?;
    }
    Ok(bundle)
}

pub fn hala_fem_public_workflow_entries() -> &'static [HalaFemPublicWorkflowEntry] {
    &HALA_FEM_PUBLIC_WORKFLOW_ENTRIES
}

pub fn hala_fem_public_workflow_entry_find(
    identifier: &str,
) -> Option<&'static HalaFemPublicWorkflowEntry> {
    let key = identifier.trim();
    if key.is_empty() {
        return None;
    }
    HALA_FEM_PUBLIC_WORKFLOW_ENTRIES
        .iter()
        .find(|entry| hala_fem_public_workflow_entry_matches(entry, key))
}

pub fn hala_fem_public_workflow_ready_for_first_usable(identifier: &str) -> bool {
    let Some(key) = hala_fem_trimmed_identifier(identifier) else {
        return false;
    };
    HALA_FEM_PUBLIC_WORKFLOW_ENTRIES
        .iter()
        .find(|entry| hala_fem_public_workflow_entry_matches(entry, &key))
        .map(|entry| entry.ready_for_first_usable)
        .unwrap_or(false)
}

pub fn hala_fem_first_usable_readiness_report() -> HalaFemFirstUsableReadinessReport {
    let workflow_entries = hala_fem_public_workflow_entries();
    let public_workflow_count = workflow_entries.len();
    let ready_public_workflow_count = workflow_entries
        .iter()
        .filter(|entry| entry.ready_for_first_usable)
        .count();
    let bridge_free_public_workflow_count = workflow_entries
        .iter()
        .filter(|entry| entry.bridge_free)
        .count();
    let foundation_ready = hala_fem_foundation_freeze_ready();
    let acceptance_all_passed = foundation_ready
        && public_workflow_count > 0
        && HALA_FEM_ACCEPTANCE_EVALUATIONS
            .iter()
            .all(|item| item.passed);
    let public_routes_ready = public_workflow_count > 0
        && ready_public_workflow_count == public_workflow_count
        && bridge_free_public_workflow_count == public_workflow_count;

    let pending_promotion_capability_ids =
        if foundation_ready && acceptance_all_passed && public_routes_ready {
            Vec::new()
        } else {
            HALA_FEM_CAPABILITY_PROMOTION_RULES
                .iter()
                .filter(|rule| rule.target_stage == HalaFemStage::FirstUsable)
                .map(|rule| rule.capability_id)
                .collect()
        };
    let blocking_bridge_ids = if bridge_free_public_workflow_count == public_workflow_count {
        Vec::new()
    } else {
        vec!["fenics_runtime_validation_bridge"]
    };

    let mut blocking_reasons = Vec::new();
    if !foundation_ready {
        blocking_reasons.push("foundation_freeze");
    }
    if !acceptance_all_passed {
        blocking_reasons.push("acceptance_gates");
    }
    if ready_public_workflow_count != public_workflow_count {
        blocking_reasons.push("public_workflows");
    }
    if !blocking_bridge_ids.is_empty() {
        blocking_reasons.push("external_bridges");
    }
    if !pending_promotion_capability_ids.is_empty() {
        blocking_reasons.push("pending_promotions");
    }

    HalaFemFirstUsableReadinessReport {
        report_id: "fem_first_usable_readiness_report",
        current_stage: HalaFemStage::FoundationFreeze,
        target_stage: HalaFemStage::FirstUsable,
        target_stage_focus: "replace_with_self_developed_weak_form_entry_before_first_usable_stage",
        status: if blocking_reasons.is_empty() {
            "ready"
        } else {
            "blocked"
        },
        foundation_ready,
        acceptance_all_passed,
        formal_object_coverage_ratio: HALA_FEM_ACCEPTANCE_REPORT.formal_object_coverage_ratio,
        workflow_coverage_ratio: HALA_FEM_ACCEPTANCE_REPORT.workflow_coverage_ratio,
        public_acceptance_case_pass_ratio: HALA_FEM_ACCEPTANCE_REPORT
            .public_acceptance_case_pass_ratio,
        public_workflow_count,
        ready_public_workflow_count,
        bridge_free_public_workflow_count,
        public_capability_count: HALA_FEM_PUBLIC_CAPABILITIES.len(),
        internal_validation_capability_count: HALA_FEM_INTERNAL_VALIDATION_CAPABILITIES.len(),
        deliverable_count: HALA_FEM_STAGE_DELIVERABLES.len(),
        integration_target_count: HALA_FEM_INTEGRATION_TARGETS.len(),
        reference_profile_count: HALA_FEM_REFERENCE_PROFILES.len(),
        hardware_lane_count: HALA_FEM_HARDWARE_LANES.len(),
        pending_promotion_capability_ids,
        blocking_bridge_ids,
        blocking_reasons,
    }
}

pub fn hala_fem_first_usable_readiness_reports() -> [HalaFemFirstUsableReadinessReport; 1] {
    [hala_fem_first_usable_readiness_report()]
}

pub fn hala_fem_first_usable_readiness_report_find(
    identifier: &str,
) -> Option<HalaFemFirstUsableReadinessReport> {
    let key = hala_fem_trimmed_identifier(identifier)?;
    let report = hala_fem_first_usable_readiness_report();
    let descriptor = hala_fem_formal_asset_descriptor_find(&key);
    if key == report.report_id || key == hala_fem_stage_name(report.target_stage) {
        return Some(report);
    }
    if let Some(item) = descriptor {
        if item.kind == "first_usable_readiness_report"
            || item.report_id == Some(report.report_id)
        {
            return Some(report);
        }
    }
    None
}

pub fn hala_fem_load_first_usable_readiness_report(
    identifier: &str,
    root: Option<&Path>,
) -> io::Result<HalaFemFirstUsableReadinessReport> {
    let report = hala_fem_first_usable_readiness_report_find(identifier).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM first-usable readiness report {identifier:?}"),
        )
    })?;
    hala_fem_validate_formal_asset("first_usable_readiness_report", root)?;
    Ok(report)
}

pub fn hala_fem_execute_public_workflow(
    identifier: &str,
    root: Option<&Path>,
    write_foundation_assets: bool,
) -> io::Result<HalaFemPublicWorkflowRun> {
    let workflow_entry = hala_fem_public_workflow_entry_find(identifier).ok_or_else(|| {
        let available = HALA_FEM_PUBLIC_WORKFLOW_ENTRIES
            .iter()
            .map(|entry| entry.entry_id)
            .collect::<Vec<_>>()
            .join(", ");
        io::Error::new(
            io::ErrorKind::NotFound,
            format!("unknown FEM public workflow {identifier:?}; available entries: {available}"),
        )
    })?;

    let written_assets = if write_foundation_assets {
        hala_fem_write_foundation_assets(root)?
    } else {
        Vec::new()
    };
    let materialized_root = if write_foundation_assets {
        let output_root = hala_fem_output_asset_root(root);
        Some(output_root.canonicalize().unwrap_or(output_root))
    } else {
        None
    };

    Ok(HalaFemPublicWorkflowRun {
        request_id: format!(
            "public_workflow_run.{}",
            workflow_entry.task_sheet_entry.task_id
        ),
        workflow_entry: *workflow_entry,
        regression_sample: workflow_entry.regression_sample,
        result_object_pack: workflow_entry.result_object_pack,
        cache_pack: workflow_entry.cache_pack,
        acceptance_evaluation: workflow_entry.acceptance_evaluation,
        workspace_entry: workflow_entry.workspace_entry,
        written_assets,
        materialized_root,
        diagnostic_tags: hala_fem_public_workflow_run_diagnostic_tags(
            workflow_entry,
            write_foundation_assets,
        ),
        bridge_free: workflow_entry.bridge_free,
        ready_for_first_usable: workflow_entry.ready_for_first_usable,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_simple_truss() {
        let mut t = Truss2D::new();
        t.add_node(0.0, 0.0);
        t.add_node(1.0, 0.0);
        t.add_element(0, 1, 200e9, 0.001);
        t.fix(0, 0);
        t.fix(0, 1);
        t.fix(1, 1);
        t.add_force(1, 0, 1000.0);
        let r = t.solve().unwrap();
        assert!(r.displacements[2] > 0.0);
    }

    #[test]
    fn test_fem_foundation_contracts() {
        let contracts = hala_fem_foundation_contracts();
        let workspace = hala_fem_workspace_entry();
        let workflow_entries = hala_fem_public_workflow_entries();
        assert_eq!(contracts.packet, HALA_FEM_FOUNDATION_PACKET);
        assert_eq!(
            contracts.version_semantics,
            HALA_FEM_FOUNDATION_VERSION_SEMANTICS
        );
        assert_eq!(contracts.capability_contracts.len(), 22);
        assert_eq!(contracts.formal_objects.len(), 4);
        assert_eq!(contracts.formal_asset_packs.len(), 3);
        assert_eq!(contracts.acceptance_gates.len(), 8);
        assert_eq!(contracts.task_sheet.len(), 2);
        assert_eq!(contracts.acceptance_cases.len(), 2);
        assert_eq!(contracts.stage_deliverables.len(), 10);
        assert_eq!(contracts.capability_promotion_rules.len(), 7);
        assert_eq!(contracts.shared_foundation_reuse_points.len(), 5);
        assert_eq!(contracts.runtime_alignment.len(), 5);
        assert_eq!(contracts.regression_samples.len(), 2);
        assert_eq!(contracts.result_object_packs.len(), 2);
        assert_eq!(contracts.assembly_solve_cache_packs.len(), 2);
        assert_eq!(contracts.acceptance_gate_evaluations.len(), 8);
        assert_eq!(contracts.acceptance_evaluations.len(), 2);
        assert_eq!(workspace.regression_samples.len(), 2);
        assert_eq!(workflow_entries.len(), 2);
        assert_eq!(hala_fem_public_capabilities().len(), 15);
        assert_eq!(hala_fem_internal_validation_capabilities().len(), 7);
        assert_eq!(hala_fem_formal_asset_descriptors().len(), 30);
        assert!(hala_fem_capability_contract_find("formal_variational_workspace_entry").is_some());
        assert!(hala_fem_formal_asset_descriptor_find("workspace_entry").is_some());
        assert!(hala_fem_formal_asset_descriptor_find("diagnostic_contract").is_some());
        assert!(hala_fem_formal_asset_descriptor_find("public_workflow_guide").is_some());
        assert!(
            hala_fem_formal_asset_descriptor_find(HALA_FEM_PERFORMANCE_BASELINE_FILE_ASSET)
                .is_some()
        );
        assert!(
            hala_fem_formal_asset_descriptor_find(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET).is_some()
        );
        assert!(hala_fem_formal_asset_descriptor_find(HALA_FEM_TASK_SHEET_FILE_ASSET).is_some());
        assert!(hala_fem_formal_object_find("weak_form_object").is_some());
        assert!(hala_fem_formal_asset_pack_find("pde_fem_result_object_pack").is_some());
        assert!(hala_fem_workflow_find("geometry_mesh_and_material_asset_loading").is_some());
        assert!(hala_fem_acceptance_gate_find("solver_residual").is_some());
        assert_eq!(
            hala_fem_acceptance_gate_passes("solver_residual"),
            Some(true)
        );
        assert!(hala_fem_foundation_freeze_ready());
        assert!(
            hala_fem_shared_foundation_reuse_point_find("shared_runtime_error_model").is_some()
        );
        assert!(hala_fem_regression_sample_find("fem_variational_teaching_example").is_some());
        assert!(hala_fem_result_object_pack_find("fem_variational_teaching_example").is_some());
        assert!(hala_fem_assembly_solve_cache_pack_find(
            "assembly_solve_cache_pack.scalar_diffusion_teaching"
        )
        .is_some());
        assert!(hala_fem_acceptance_gate_evaluation_find("solver_residual").is_some());
        assert!(hala_fem_acceptance_evaluation_find(
            "acceptance_case.fem_variational_teaching_example"
        )
        .is_some());
        assert!(hala_fem_public_workflow_entry_find("task.fem.weak_form.teaching.001").is_some());
        assert_eq!(
            contracts.acceptance_cases[0].solver_residual_threshold,
            1.0e-9
        );
        assert_eq!(
            workspace.asset_path,
            "desktop_shell.workspace/variational_workspace_entry"
        );
        assert_eq!(
            workspace.acceptance_report_id,
            "acceptance_report.weak_form_variational_framework"
        );
        assert!(hala_fem_foundation_json().contains("\"formal_asset_packs\""));
        assert!(hala_fem_foundation_json().contains("\"result_object_pack\""));
        assert!(hala_fem_foundation_json().contains("\"shared_foundation_reuse_points\""));
        assert!(
            hala_fem_diagnostic_contract_json().contains("\"category\": \"diagnostic_contract\"")
        );
        assert!(
            hala_fem_performance_baseline_json().contains("\"category\": \"performance_baseline\"")
        );
        assert!(hala_fem_public_workflow_guide_json().contains("\"public_commitments\""));
        assert!(hala_fem_reference_workflow_guide_json().contains("\"reference_boundaries\""));
        assert!(hala_fem_hardware_promotion_plan_json().contains("\"candidate_lanes\""));
        assert!(hala_fem_external_bridge_exit_plan_json().contains("\"exit_checklist\""));
        assert!(hala_fem_task_sheet_jsonl().contains("\"task_id\""));
        assert!(hala_fem_workspace_entry_json().contains("\"entry_id\""));

        let result_bundle =
            hala_fem_formal_asset_descriptor_find("pde_fem_result_object_pack").unwrap();
        assert_eq!(result_bundle.kind, "formal_asset_pack_bundle");
        assert_eq!(result_bundle.members.len(), 4);
        assert_eq!(
            result_bundle.members[3],
            "pde_fem_result_object_pack/result_object_pack"
        );

        let workspace_descriptor =
            hala_fem_formal_asset_descriptor_find(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET).unwrap();
        assert_eq!(
            workspace_descriptor.entry_id,
            Some("workspace_entry.weak_form_variational_framework")
        );
        assert_eq!(
            workspace_descriptor.file_asset,
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET
        );
    }

    #[test]
    fn test_fem_first_usable_readiness_report() {
        let report = hala_fem_first_usable_readiness_report();

        assert_eq!(report.report_id, "fem_first_usable_readiness_report");
        assert_eq!(report.current_stage, HalaFemStage::FoundationFreeze);
        assert_eq!(report.target_stage, HalaFemStage::FirstUsable);
        assert_eq!(
            report.target_stage_focus,
            "replace_with_self_developed_weak_form_entry_before_first_usable_stage"
        );
        assert_eq!(report.status, "ready");
        assert!(report.foundation_ready);
        assert!(report.acceptance_all_passed);
        assert_eq!(report.formal_object_coverage_ratio, 1.0);
        assert_eq!(report.workflow_coverage_ratio, 1.0);
        assert_eq!(report.public_acceptance_case_pass_ratio, 1.0);
        assert_eq!(report.public_workflow_count, 2);
        assert_eq!(report.ready_public_workflow_count, 2);
        assert_eq!(report.bridge_free_public_workflow_count, 2);
        assert_eq!(report.public_capability_count, 15);
        assert_eq!(report.internal_validation_capability_count, 7);
        assert_eq!(report.deliverable_count, 10);
        assert_eq!(report.integration_target_count, 3);
        assert_eq!(report.reference_profile_count, 3);
        assert_eq!(report.hardware_lane_count, 4);
        assert!(report.pending_promotion_capability_ids.is_empty());
        assert!(report.blocking_bridge_ids.is_empty());
        assert!(report.blocking_reasons.is_empty());
    }

    #[test]
    fn test_fem_workspace_entry_helpers_accept_entry_and_asset_aliases() {
        let entry = hala_fem_workspace_entry();

        assert_eq!(hala_fem_workspace_entries(), [entry]);
        assert_eq!(hala_fem_workspace_entry_find("workspace_entry"), Some(entry));
        assert_eq!(hala_fem_workspace_entry_find(entry.entry_id), Some(entry));
        assert_eq!(hala_fem_workspace_entry_find(entry.asset_path), Some(entry));
        assert_eq!(
            hala_fem_workspace_entry_find(HALA_FEM_WORKSPACE_ENTRY_ASSET),
            Some(entry)
        );
        assert_eq!(
            hala_fem_workspace_entry_find(HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET),
            Some(entry)
        );
        assert_eq!(
            hala_fem_workspace_entry_find("workspace_entry/variational_workspace_entry.json"),
            Some(entry)
        );
        assert_eq!(
            hala_fem_workspace_entry_find("variational_workspace_entry.json"),
            Some(entry)
        );
        assert_eq!(hala_fem_workspace_entry_find("missing.workspace.entry"), None);
    }

    #[test]
    fn test_fem_first_usable_readiness_helpers_accept_stage_and_asset_aliases() {
        let report = hala_fem_first_usable_readiness_report();

        assert_eq!(
            hala_fem_first_usable_readiness_reports(),
            [report.clone()]
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find(report.report_id),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find("first_usable"),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find("first_usable_readiness_report"),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find(
                HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET
            ),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find(
                "assets/variational_first_usable_readiness.json"
            ),
            Some(report.clone())
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find(
                "variational_first_usable_readiness.json"
            ),
            Some(report)
        );
        assert_eq!(
            hala_fem_first_usable_readiness_report_find("missing.readiness.report"),
            None
        );
    }

    #[test]
    fn test_fem_stage_deliverable_asset_descriptor_find() {
        let result_pack_descriptor =
            hala_fem_stage_deliverable_asset_descriptor_find("foundation_function_contracts")
                .unwrap();
        assert_eq!(
            result_pack_descriptor.asset_id,
            "pde_fem_result_object_pack"
        );
        assert_eq!(result_pack_descriptor.kind, "formal_asset_pack_bundle");

        let workspace_deliverable = HalaFemStageDeliverable {
            deliverable_id: "synthetic.workspace.deliverable",
            category: "workspace_entry",
            asset_path: "synthetic.workspace.logical_asset",
        };
        let workspace_descriptors = [HalaFemFormalAssetDescriptor {
            asset_id: "workspace_entry",
            kind: "workspace_entry",
            storage: "json",
            file_asset: HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            logical_asset: Some("synthetic.workspace.logical_asset"),
            members: &[],
            commitment: HalaFemCommitmentLevel::PublicMainline,
            sample_id: None,
            report_id: None,
            entry_id: Some("workspace_entry.weak_form_variational_framework"),
            public: None,
        }];
        let workspace_descriptor = hala_fem_stage_deliverable_asset_descriptor_resolve(
            &workspace_deliverable,
            &workspace_descriptors,
        )
        .unwrap();
        assert_eq!(workspace_descriptor.asset_id, "workspace_entry");
        assert_eq!(
            workspace_descriptor.logical_asset,
            Some("synthetic.workspace.logical_asset")
        );

        assert!(
            hala_fem_stage_deliverable_asset_descriptor_find("missing.foundation.deliverable")
                .is_none()
        );
    }

    #[test]
    fn test_fem_formal_file_asset_lookup_and_roundtrip() {
        assert_eq!(hala_fem_formal_file_assets().len(), 10);
        assert!(
            hala_fem_formal_file_asset_find("assets/variational_foundation_freeze.json").is_some()
        );
        assert!(hala_fem_formal_file_asset_find(HALA_FEM_WORKSPACE_ENTRY_ASSET).is_some());
        assert!(hala_fem_formal_file_asset_find(HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET).is_some());
        assert!(hala_fem_formal_file_asset_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET).is_some());

        let workspace_payload = hala_fem_formal_file_asset(HALA_FEM_WORKSPACE_ENTRY_ASSET).unwrap();
        assert!(workspace_payload.contains("\"entry_id\""));
        let readiness_payload =
            hala_fem_formal_file_asset("first_usable_readiness_report").unwrap();
        assert!(readiness_payload.contains("\"report_id\""));

        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_variational_asset_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));

        let written_path = hala_fem_formal_file_asset_write(
            HALA_FEM_WORKSPACE_ENTRY_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();
        assert!(written_path.exists());

        let reread = hala_fem_formal_file_asset_read(
            HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();
        assert_eq!(reread, workspace_payload);

        std::fs::write(
            &written_path,
            format!("\u{feff}{}", workspace_payload.replace('\n', "\r\n")),
        )
        .unwrap();
        hala_fem_formal_file_asset_validate(
            HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_foundation_asset_statuses_track_materialized_and_drifted_sets() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_variational_asset_status_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let workspace_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("workspace_entry")
            .join(HALA_FEM_WORKSPACE_ENTRY_ASSET);

        let missing_statuses =
            hala_fem_foundation_asset_statuses(Some(temp_root.as_path())).unwrap();
        assert_eq!(missing_statuses.len(), hala_fem_formal_file_assets().len());
        assert!(missing_statuses
            .iter()
            .all(|status| !status.exists && !status.in_sync));
        assert!(!hala_fem_foundation_assets_in_sync(Some(temp_root.as_path())).unwrap());

        hala_fem_write_foundation_assets(Some(temp_root.as_path())).unwrap();
        let materialized_statuses =
            hala_fem_foundation_asset_statuses(Some(temp_root.as_path())).unwrap();
        let status_paths = materialized_statuses
            .iter()
            .map(|status| status.asset_path)
            .collect::<Vec<_>>();
        let descriptor_paths = hala_fem_formal_file_assets()
            .iter()
            .map(|descriptor| descriptor.file_asset)
            .collect::<Vec<_>>();

        assert_eq!(status_paths, descriptor_paths);
        assert!(materialized_statuses
            .iter()
            .all(|status| status.exists && status.in_sync));
        assert!(hala_fem_foundation_assets_in_sync(Some(temp_root.as_path())).unwrap());

        std::fs::write(
            &workspace_path,
            "{\"entry_id\":\"workspace_entry.invalid\"}\n",
        )
        .unwrap();
        let drifted_status = hala_fem_foundation_asset_status(
            HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();
        assert!(drifted_status.exists);
        assert!(!drifted_status.in_sync);
        assert!(!hala_fem_foundation_assets_in_sync(Some(temp_root.as_path())).unwrap());

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_formal_asset_list_covers_frozen_entrypoints() {
        let listed = hala_fem_list_formal_assets();
        let unique = listed.iter().copied().collect::<BTreeSet<_>>();

        assert_eq!(listed.len(), unique.len());
        assert!(listed.binary_search(&"foundation_manifest").is_ok());
        assert!(listed
            .binary_search(&HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET)
            .is_ok());
        assert!(listed
            .binary_search(&HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET)
            .is_ok());
        assert!(listed
            .binary_search(&"workspace_entry/variational_workspace_entry.json")
            .is_ok());
        assert!(listed
            .binary_search(&"assets/variational_first_usable_readiness.json")
            .is_ok());
        assert!(listed
            .binary_search(&"variational_workspace_entry.json")
            .is_ok());
        assert!(listed
            .binary_search(&"variational_first_usable_readiness.json")
            .is_ok());
        assert!(listed
            .binary_search(&"first_usable_readiness_report")
            .is_ok());
        assert!(listed
            .binary_search(&HALA_FEM_FIRST_USABLE_READINESS_FILE_ASSET)
            .is_ok());
        assert!(listed
            .binary_search(&"pde_fem_result_object_pack/result_object_pack/teaching_example")
            .is_ok());
        assert!(listed
            .binary_search(
                &"assembly_and_solver_cache_pack/assembly_solve_cache_pack/research_reproduction"
            )
            .is_ok());
    }

    #[test]
    fn test_fem_validated_loaders_reopen_frozen_assets_from_disk() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_variational_loader_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let workspace_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("workspace_entry")
            .join(HALA_FEM_WORKSPACE_ENTRY_ASSET);
        let readiness_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("assets")
            .join(HALA_FEM_FIRST_USABLE_READINESS_ASSET);
        let workspace_payload = hala_fem_formal_file_asset("workspace_entry").unwrap();

        let written_paths = hala_fem_write_foundation_assets(Some(temp_root.as_path())).unwrap();
        assert_eq!(written_paths.len(), hala_fem_formal_file_assets().len());
        hala_fem_formal_file_asset_validate(
            HALA_FEM_FOUNDATION_MANIFEST_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();
        hala_fem_formal_file_asset_validate(
            "first_usable_readiness_report",
            Some(temp_root.as_path()),
        )
        .unwrap();
        assert!(readiness_path.exists());

        let contracts = hala_fem_load_foundation_manifest(Some(temp_root.as_path())).unwrap();
        assert_eq!(contracts.packet, HALA_FEM_FOUNDATION_PACKET);
        assert_eq!(
            contracts.version_semantics,
            HALA_FEM_FOUNDATION_VERSION_SEMANTICS
        );

        let task_sheet = hala_fem_load_task_sheet(Some(temp_root.as_path())).unwrap();
        assert_eq!(task_sheet.len(), HALA_FEM_TASK_SHEET.len());
        assert_eq!(task_sheet[0].task_id, "task.fem.weak_form.teaching.001");

        std::fs::write(
            &workspace_path,
            format!("\u{feff}{}", workspace_payload.replace('\n', "\r\n")),
        )
        .unwrap();
        let workspace = hala_fem_load_workspace_entry(Some(temp_root.as_path())).unwrap();
        assert_eq!(
            workspace.entry_id,
            "workspace_entry.weak_form_variational_framework"
        );
        assert_eq!(
            hala_fem_load_first_usable_readiness_report(
                "assets/variational_first_usable_readiness.json",
                Some(temp_root.as_path())
            )
            .unwrap(),
            hala_fem_first_usable_readiness_report()
        );
        let missing_readiness_error = hala_fem_load_first_usable_readiness_report(
            "missing.readiness.report",
            Some(temp_root.as_path()),
        )
        .unwrap_err();
        assert_eq!(missing_readiness_error.kind(), io::ErrorKind::NotFound);

        std::fs::write(
            &workspace_path,
            "{\"entry_id\":\"workspace_entry.invalid\"}\n",
        )
        .unwrap();
        let error = hala_fem_load_workspace_entry(Some(temp_root.as_path())).unwrap_err();
        assert_eq!(error.kind(), io::ErrorKind::InvalidData);

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_generic_formal_asset_validation_uses_backing_freeze_files() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_variational_validate_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let foundation_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("assets")
            .join(HALA_FEM_FOUNDATION_MANIFEST_ASSET);

        hala_fem_write_foundation_assets(Some(temp_root.as_path())).unwrap();

        hala_fem_validate_formal_asset("foundation_manifest", Some(temp_root.as_path())).unwrap();
        hala_fem_validate_formal_asset("foundation_packet", Some(temp_root.as_path())).unwrap();
        hala_fem_validate_formal_asset(
            "pde_fem_result_object_pack/result_object_pack/teaching_example",
            Some(temp_root.as_path()),
        )
        .unwrap();
        hala_fem_validate_formal_asset(
            HALA_FEM_WORKSPACE_ENTRY_LOGICAL_ASSET,
            Some(temp_root.as_path()),
        )
        .unwrap();

        std::fs::write(
            &foundation_path,
            "{\"packet_id\":\"P1-FEM-VARIATIONAL-999\"}\n",
        )
        .unwrap();
        let drift_error =
            hala_fem_validate_formal_asset("foundation_packet", Some(temp_root.as_path()))
                .unwrap_err();
        assert_eq!(drift_error.kind(), io::ErrorKind::InvalidData);

        let missing_error =
            hala_fem_validate_formal_asset("missing_formal_asset", Some(temp_root.as_path()))
                .unwrap_err();
        assert_eq!(missing_error.kind(), io::ErrorKind::NotFound);

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_public_workflow_run_materialization() {
        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_variational_run_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));

        let run = hala_fem_execute_public_workflow(
            "public_workflow_entry.task.fem.weak_form.teaching.001",
            Some(temp_root.as_path()),
            true,
        )
        .unwrap();

        assert_eq!(
            run.request_id,
            "public_workflow_run.task.fem.weak_form.teaching.001"
        );
        assert!(run.bridge_free);
        assert!(run.ready_for_first_usable);
        assert_eq!(
            run.workflow_entry.entry_id,
            "public_workflow_entry.task.fem.weak_form.teaching.001"
        );
        assert_eq!(run.written_assets.len(), 10);
        assert!(run.materialized_root.is_some());
        assert_eq!(
            run.diagnostic_tags,
            vec![
                "shared_runtime_error_model",
                "diagnostic_tag_reuse",
                "tensor_sparse_container_reuse",
                "weak_boundary_confirmation",
                "boundary_confirmation",
                "teaching_example",
                "scalar_diffusion",
                "weak_form_frozen_object",
                "public_sample",
                "acceptance_passed",
                "bridge_free_route",
                "first_usable_ready",
                "foundation_assets_materialized",
            ]
        );
        for path in &run.written_assets {
            assert!(path.exists(), "expected materialized asset at {:?}", path);
        }

        let manifest_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("assets")
            .join(HALA_FEM_FOUNDATION_MANIFEST_ASSET);
        let workspace_path = temp_root
            .join("rsrc")
            .join("hala-fem")
            .join("workspace_entry")
            .join(HALA_FEM_WORKSPACE_ENTRY_ASSET);
        assert!(manifest_path.exists());
        assert!(workspace_path.exists());
        assert_eq!(
            hala_fem_formal_file_asset_read("foundation_manifest", Some(temp_root.as_path()))
                .unwrap(),
            hala_fem_formal_file_asset("foundation_manifest").unwrap()
        );
        assert_eq!(
            hala_fem_formal_file_asset_read(
                HALA_FEM_WORKSPACE_ENTRY_ASSET,
                Some(temp_root.as_path())
            )
            .unwrap(),
            hala_fem_formal_file_asset("workspace_entry").unwrap()
        );

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_public_workflow_run_diagnostic_tags_follow_shared_runtime_contract() {
        let run =
            hala_fem_execute_public_workflow("task.fem.mesh_research.001", None, false).unwrap();

        assert_eq!(
            run.diagnostic_tags,
            vec![
                "shared_runtime_error_model",
                "diagnostic_tag_reuse",
                "tensor_sparse_container_reuse",
                "weak_boundary_confirmation",
                "boundary_confirmation",
                "research_reproduction",
                "mesh_and_element_management",
                "linear_elasticity_patch_test",
                "public_sample",
                "acceptance_passed",
                "bridge_free_route",
                "first_usable_ready",
            ]
        );
    }

    #[test]
    fn test_fem_public_workflow_ready_for_first_usable_helper() {
        assert!(hala_fem_public_workflow_ready_for_first_usable(
            "public_workflow_entry.task.fem.weak_form.teaching.001"
        ));
        assert!(hala_fem_public_workflow_ready_for_first_usable(
            "task.fem.mesh_research.001"
        ));
        assert!(!hala_fem_public_workflow_ready_for_first_usable(
            "missing.public.workflow"
        ));
    }

    #[test]
    fn test_fem_foundation_documents_find_and_load() {
        let document = hala_fem_foundation_document_find("diagnostic_contract").unwrap();

        assert_eq!(
            document.document_id,
            "diagnostic_contract.weak_form_variational_framework"
        );
        assert_eq!(
            hala_fem_foundation_document_find(HALA_FEM_DIAGNOSTIC_CONTRACT_FILE_ASSET),
            Some(document)
        );
        assert_eq!(
            hala_fem_foundation_document_find(HALA_FEM_DIAGNOSTIC_CONTRACT_ASSET),
            Some(document)
        );
        assert_eq!(
            hala_fem_foundation_document_find("variational_diagnostic_contract.json"),
            Some(document)
        );
        assert_eq!(
            hala_fem_load_foundation_document(document.document_id, None).unwrap(),
            document
        );
        assert_eq!(document.payload, hala_fem_diagnostic_contract_json());

        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_foundation_document_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let _ = hala_fem_write_foundation_assets(Some(temp_root.as_path())).unwrap();

        assert_eq!(
            hala_fem_load_foundation_document(
                "variational_diagnostic_contract.json",
                Some(temp_root.as_path())
            )
            .unwrap(),
            document
        );

        let _ = std::fs::remove_dir_all(temp_root);
    }

    #[test]
    fn test_fem_foundation_stage_bundle_find_and_load() {
        let bundle = hala_fem_foundation_stage_bundle();

        assert_eq!(
            hala_fem_foundation_stage_bundles(),
            [hala_fem_foundation_stage_bundle()]
        );
        assert_eq!(
            hala_fem_foundation_stage_bundle_find(HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID),
            Some(hala_fem_foundation_stage_bundle())
        );
        assert_eq!(
            hala_fem_foundation_stage_bundle_find("foundation_freeze"),
            Some(hala_fem_foundation_stage_bundle())
        );
        assert_eq!(
            hala_fem_foundation_stage_bundle_find(HALA_FEM_FOUNDATION_PACKET),
            Some(hala_fem_foundation_stage_bundle())
        );
        assert_eq!(
            hala_fem_foundation_stage_bundle_find(HALA_FEM_WORKSPACE_ENTRY_ASSET),
            Some(hala_fem_foundation_stage_bundle())
        );
        assert_eq!(
            hala_fem_foundation_stage_bundle_find(HALA_FEM_FIRST_USABLE_READINESS_ASSET),
            Some(hala_fem_foundation_stage_bundle())
        );
        assert_eq!(bundle.foundation_documents.len(), 6);
        assert_eq!(bundle.formal_file_assets.len(), 10);
        assert_eq!(bundle.workspace_entry, hala_fem_workspace_entry());
        assert_eq!(
            bundle.first_usable_readiness_report,
            hala_fem_first_usable_readiness_report()
        );

        let temp_root = std::env::temp_dir().join(format!(
            "hala_fem_foundation_stage_bundle_{}_{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let _ = hala_fem_write_foundation_assets(Some(temp_root.as_path())).unwrap();

        assert_eq!(
            hala_fem_load_foundation_stage_bundle(
                HALA_FEM_FOUNDATION_STAGE_BUNDLE_ID,
                Some(temp_root.as_path())
            )
            .unwrap(),
            bundle
        );

        let _ = std::fs::remove_dir_all(temp_root);
    }
}
