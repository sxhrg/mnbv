//! Numeric quadrature and adaptive trace objects for Topic 09.

use core::f64::consts::PI;
use std::collections::BTreeMap;

#[derive(Debug, Clone, PartialEq)]
pub struct QuadResult {
    pub value: f64,
    pub error_estimate: f64,
    pub n_evals: u32,
    pub converged: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct QuadOptions {
    pub tol_abs: f64,
    pub tol_rel: f64,
    pub max_subdivisions: u32,
    pub max_evals: u32,
}

impl Default for QuadOptions {
    fn default() -> Self {
        Self {
            tol_abs: 1e-12,
            tol_rel: 1e-12,
            max_subdivisions: 200,
            max_evals: 10_000,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum QuadratureDomainKind {
    Finite,
    Reversed,
    Transformed,
}

impl QuadratureDomainKind {
    pub fn as_str(self) -> &'static str {
        match self {
            QuadratureDomainKind::Finite => "finite",
            QuadratureDomainKind::Reversed => "reversed",
            QuadratureDomainKind::Transformed => "transformed",
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct QuadratureDomainObject {
    pub object_id: &'static str,
    pub domain_kind: QuadratureDomainKind,
    pub lower_bound: f64,
    pub upper_bound: f64,
    pub orientation_sign: i8,
    pub transform_name: &'static str,
    pub workspace_route: &'static str,
    pub scheduler_route: &'static str,
    pub project_route: &'static str,
}

impl QuadratureDomainObject {
    pub fn from_interval(a: f64, b: f64) -> Self {
        let (lower_bound, upper_bound, orientation_sign, domain_kind) = if a <= b {
            (a, b, 1, QuadratureDomainKind::Finite)
        } else {
            (b, a, -1, QuadratureDomainKind::Reversed)
        };

        Self {
            object_id: "integration_domain_object",
            domain_kind,
            lower_bound,
            upper_bound,
            orientation_sign,
            transform_name: "identity",
            workspace_route: "hala://desktop/numeric/quadrature/integration_domain_object",
            scheduler_route: "hala://scheduler/numeric/quadrature/integration_domain_object",
            project_route: "hala://project/numeric/quadrature/integration_domain_object",
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct SubintervalNodeRecord {
    pub node_id: u32,
    pub parent_id: Option<u32>,
    pub lower_bound: f64,
    pub upper_bound: f64,
    pub depth: u32,
    pub local_value: f64,
    pub local_error: f64,
    pub accepted: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct SubintervalTreeRecord {
    pub object_id: &'static str,
    pub nodes: Vec<SubintervalNodeRecord>,
    pub workspace_route: &'static str,
    pub scheduler_route: &'static str,
    pub project_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ErrorBucketRecord {
    pub depth: u32,
    pub visit_count: u32,
    pub accumulated_error: f64,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ErrorAccumulationTableRecord {
    pub object_id: &'static str,
    pub buckets: Vec<ErrorBucketRecord>,
    pub total_error_estimate: f64,
    pub workspace_route: &'static str,
    pub scheduler_route: &'static str,
    pub project_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct AdaptiveTraceEntry {
    pub node_id: u32,
    pub parent_id: Option<u32>,
    pub lower_bound: f64,
    pub upper_bound: f64,
    pub depth: u32,
    pub tolerance: f64,
    pub value: f64,
    pub error_estimate: f64,
    pub accepted: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct AdaptiveTraceRecord {
    pub object_id: &'static str,
    pub entries: Vec<AdaptiveTraceEntry>,
    pub converged: bool,
    pub n_evals: u32,
    pub n_subdivisions: u32,
    pub workspace_route: &'static str,
    pub scheduler_route: &'static str,
    pub project_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct QuadratureFoundationProbe {
    pub domain: QuadratureDomainObject,
    pub subinterval_tree: SubintervalTreeRecord,
    pub error_table: ErrorAccumulationTableRecord,
    pub adaptive_trace: AdaptiveTraceRecord,
    pub result: QuadResult,
}

#[derive(Debug, Default)]
struct AdaptiveCollector {
    next_node_id: u32,
    nodes: Vec<SubintervalNodeRecord>,
    trace_entries: Vec<AdaptiveTraceEntry>,
    error_buckets: BTreeMap<u32, ErrorBucketRecord>,
}

impl AdaptiveCollector {
    fn next_id(&mut self) -> u32 {
        let id = self.next_node_id;
        self.next_node_id += 1;
        id
    }

    fn record_node(&mut self, node: SubintervalNodeRecord) {
        self.nodes.push(node);
    }

    fn record_trace(&mut self, entry: AdaptiveTraceEntry) {
        self.trace_entries.push(entry);
    }

    fn record_error(&mut self, depth: u32, error_estimate: f64) {
        let bucket = self
            .error_buckets
            .entry(depth)
            .or_insert(ErrorBucketRecord {
                depth,
                visit_count: 0,
                accumulated_error: 0.0,
            });
        bucket.visit_count += 1;
        bucket.accumulated_error += error_estimate.abs();
    }

    fn finish(
        self,
        domain: QuadratureDomainObject,
        result: QuadResult,
    ) -> QuadratureFoundationProbe {
        let buckets: Vec<ErrorBucketRecord> = self.error_buckets.into_values().collect();
        let total_error_estimate = buckets
            .iter()
            .map(|bucket| bucket.accumulated_error)
            .sum::<f64>();
        let n_subdivisions = self.nodes.iter().filter(|node| !node.accepted).count() as u32;

        QuadratureFoundationProbe {
            domain,
            subinterval_tree: SubintervalTreeRecord {
                object_id: "subinterval_tree_record",
                nodes: self.nodes,
                workspace_route: "hala://desktop/numeric/quadrature/subinterval_tree_record",
                scheduler_route: "hala://scheduler/numeric/quadrature/subinterval_tree_record",
                project_route: "hala://project/numeric/quadrature/subinterval_tree_record",
            },
            error_table: ErrorAccumulationTableRecord {
                object_id: "error_accumulation_table",
                buckets,
                total_error_estimate,
                workspace_route: "hala://desktop/numeric/quadrature/error_accumulation_table",
                scheduler_route: "hala://scheduler/numeric/quadrature/error_accumulation_table",
                project_route: "hala://project/numeric/quadrature/error_accumulation_table",
            },
            adaptive_trace: AdaptiveTraceRecord {
                object_id: "adaptive_trace_record",
                entries: self.trace_entries,
                converged: result.converged,
                n_evals: result.n_evals,
                n_subdivisions,
                workspace_route: "hala://desktop/numeric/quadrature/adaptive_trace_record",
                scheduler_route: "hala://scheduler/numeric/quadrature/adaptive_trace_record",
                project_route: "hala://project/numeric/quadrature/adaptive_trace_record",
            },
            result,
        }
    }
}

pub fn trapezoid(f: impl Fn(f64) -> f64, a: f64, b: f64, n: usize) -> f64 {
    let h = (b - a) / n as f64;
    let mut s = 0.5 * (f(a) + f(b));
    for i in 1..n {
        s += f(a + i as f64 * h);
    }
    s * h
}

pub fn simpson(f: impl Fn(f64) -> f64, a: f64, b: f64, n: usize) -> f64 {
    let n = if n % 2 == 0 { n } else { n + 1 };
    let h = (b - a) / n as f64;
    let mut s = f(a) + f(b);
    for i in 1..n {
        s += if i % 2 == 0 { 2.0 } else { 4.0 } * f(a + i as f64 * h);
    }
    s * h / 3.0
}

pub fn romberg(f: impl Fn(f64) -> f64, a: f64, b: f64, tol: f64, max_iter: usize) -> QuadResult {
    let max_k = max_iter.min(20);
    let mut r = vec![vec![0.0; max_k]; max_k];
    r[0][0] = 0.5 * (b - a) * (f(a) + f(b));
    let mut evals = 2u32;
    let mut n = 1usize;

    for k in 1..max_k {
        n *= 2;
        let h = (b - a) / n as f64;
        let mut sum = 0.0;
        for i in (1..n).step_by(2) {
            sum += f(a + i as f64 * h);
            evals += 1;
        }
        r[k][0] = 0.5 * r[k - 1][0] + h * sum;

        let mut p4 = 1.0;
        for j in 1..=k {
            p4 *= 4.0;
            r[k][j] = (p4 * r[k][j - 1] - r[k - 1][j - 1]) / (p4 - 1.0);
        }

        let err = (r[k][k] - r[k - 1][k - 1]).abs();
        if err < tol {
            return QuadResult {
                value: r[k][k],
                error_estimate: err,
                n_evals: evals,
                converged: true,
            };
        }
    }

    let k = max_k - 1;
    QuadResult {
        value: r[k][k],
        error_estimate: (r[k][k] - r[k - 1][k - 1]).abs(),
        n_evals: evals,
        converged: false,
    }
}

const GL5_X: [f64; 5] = [
    -0.9061798459386640,
    -0.5384693101056831,
    0.0,
    0.5384693101056831,
    0.9061798459386640,
];

const GL5_W: [f64; 5] = [
    0.2369268850561891,
    0.4786286704993665,
    0.5688888888888889,
    0.4786286704993665,
    0.2369268850561891,
];

pub fn gauss_legendre(f: impl Fn(f64) -> f64, a: f64, b: f64, panels: usize) -> f64 {
    let panels = panels.max(1);
    let h = (b - a) / panels as f64;
    let mut total = 0.0;
    for p in 0..panels {
        let pa = a + p as f64 * h;
        let mid = pa + 0.5 * h;
        let half = 0.5 * h;
        for j in 0..5 {
            total += GL5_W[j] * f(mid + half * GL5_X[j]) * half;
        }
    }
    total
}

const K15_X: [f64; 15] = [
    -0.9914553711208126,
    -0.9491079123427585,
    -0.8648644233597691,
    -0.7415311855993945,
    -0.5860872354676911,
    -0.4058451513773972,
    -0.2077849550078985,
    0.0,
    0.2077849550078985,
    0.4058451513773972,
    0.5860872354676911,
    0.7415311855993945,
    0.8648644233597691,
    0.9491079123427585,
    0.9914553711208126,
];

const K15_W: [f64; 15] = [
    0.0229353220105292,
    0.0630920926299786,
    0.1047900103222502,
    0.1406532597155259,
    0.1690047266392679,
    0.1903505780647854,
    0.2044329400752989,
    0.2094821410847278,
    0.2044329400752989,
    0.1903505780647854,
    0.1690047266392679,
    0.1406532597155259,
    0.1047900103222502,
    0.0630920926299786,
    0.0229353220105292,
];

const G7_W: [f64; 7] = [
    0.1294849661688697,
    0.2797053914892767,
    0.3818300505051189,
    0.4179591836734694,
    0.3818300505051189,
    0.2797053914892767,
    0.1294849661688697,
];

fn gk15(f: &dyn Fn(f64) -> f64, a: f64, b: f64) -> (f64, f64, u32) {
    let mid = 0.5 * (a + b);
    let half = 0.5 * (b - a);
    let values: Vec<f64> = (0..15).map(|i| f(mid + half * K15_X[i])).collect();
    let kronrod = (0..15).map(|i| K15_W[i] * values[i]).sum::<f64>() * half;
    let gauss = (0..7).map(|i| G7_W[i] * values[2 * i + 1]).sum::<f64>() * half;
    (kronrod, (kronrod - gauss).abs(), 15)
}

fn max_depth_from_subdivisions(max_subdivisions: u32) -> u32 {
    let mut depth = 0;
    let mut n = max_subdivisions.max(1);
    while n > 1 {
        n >>= 1;
        depth += 1;
    }
    depth
}

fn adaptive_rec_traced(
    f: &dyn Fn(f64) -> f64,
    a: f64,
    b: f64,
    tol_abs: f64,
    tol_rel: f64,
    depth: u32,
    parent_id: Option<u32>,
    total_evals: &mut u32,
    max_evals: u32,
    collector: &mut AdaptiveCollector,
) -> (f64, f64) {
    let node_id = collector.next_id();
    let (value, error_estimate, evals) = gk15(f, a, b);
    *total_evals += evals;

    let tolerance = tol_abs.max(tol_rel * value.abs());
    let accepted = error_estimate <= tolerance || depth == 0 || *total_evals >= max_evals;

    collector.record_error(depth, error_estimate);
    collector.record_trace(AdaptiveTraceEntry {
        node_id,
        parent_id,
        lower_bound: a,
        upper_bound: b,
        depth,
        tolerance,
        value,
        error_estimate,
        accepted,
    });

    if accepted {
        collector.record_node(SubintervalNodeRecord {
            node_id,
            parent_id,
            lower_bound: a,
            upper_bound: b,
            depth,
            local_value: value,
            local_error: error_estimate,
            accepted: true,
        });
        return (value, error_estimate);
    }

    let mid = 0.5 * (a + b);
    let (left_value, left_error) = adaptive_rec_traced(
        f,
        a,
        mid,
        tol_abs * 0.5,
        tol_rel,
        depth - 1,
        Some(node_id),
        total_evals,
        max_evals,
        collector,
    );
    let (right_value, right_error) = adaptive_rec_traced(
        f,
        mid,
        b,
        tol_abs * 0.5,
        tol_rel,
        depth - 1,
        Some(node_id),
        total_evals,
        max_evals,
        collector,
    );

    collector.record_node(SubintervalNodeRecord {
        node_id,
        parent_id,
        lower_bound: a,
        upper_bound: b,
        depth,
        local_value: left_value + right_value,
        local_error: left_error + right_error,
        accepted: false,
    });

    (left_value + right_value, left_error + right_error)
}

pub fn adaptive_with_trace(
    f: impl Fn(f64) -> f64,
    a: f64,
    b: f64,
    opts: &QuadOptions,
) -> QuadratureFoundationProbe {
    let mut collector = AdaptiveCollector::default();
    let mut total_evals = 0u32;
    let max_depth = max_depth_from_subdivisions(opts.max_subdivisions);
    let domain = QuadratureDomainObject::from_interval(a, b);
    let (value, error_estimate) = adaptive_rec_traced(
        &f,
        a,
        b,
        opts.tol_abs,
        opts.tol_rel,
        max_depth,
        None,
        &mut total_evals,
        opts.max_evals,
        &mut collector,
    );
    let tolerance = opts.tol_abs.max(opts.tol_rel * value.abs());
    let result = QuadResult {
        value,
        error_estimate,
        n_evals: total_evals,
        converged: error_estimate <= tolerance,
    };
    collector.finish(domain, result)
}

pub fn adaptive(f: impl Fn(f64) -> f64, a: f64, b: f64, opts: &QuadOptions) -> QuadResult {
    adaptive_with_trace(f, a, b, opts).result
}

pub fn execute_quadrature_foundation_probe() -> QuadratureFoundationProbe {
    let opts = QuadOptions {
        tol_abs: 1e-12,
        tol_rel: 1e-12,
        max_subdivisions: 64,
        max_evals: 2048,
    };
    adaptive_with_trace(|x| (-50.0 * x).exp(), 0.0, 1.0, &opts)
}

pub fn tanh_sinh(f: impl Fn(f64) -> f64, a: f64, b: f64, tol: f64) -> QuadResult {
    if a == b {
        return QuadResult {
            value: 0.0,
            error_estimate: 0.0,
            n_evals: 0,
            converged: true,
        };
    }

    let (left, right, sign) = if a < b { (a, b, 1.0) } else { (b, a, -1.0) };
    let mid = 0.5 * (left + right);
    let half = 0.5 * (right - left);
    let pi_over_two = PI / 2.0;

    let mut h = 1.0;
    let mut prev_value: Option<f64> = None;
    let mut last_value = 0.0;
    let mut last_error = f64::INFINITY;
    let mut total_evals = 0u32;

    for _ in 0..12 {
        h *= 0.5;
        let mut sum = 0.0;
        let mut evals_this_level = 0u32;

        for k in 0..=400 {
            let t = k as f64 * h;
            let u = pi_over_two * t.sinh();
            let x = u.tanh();
            let weight = pi_over_two * t.cosh() / (u.cosh() * u.cosh());

            if k > 0 && (weight < 1e-18 || x.abs() >= 1.0) {
                break;
            }

            if k == 0 {
                sum += weight * f(mid);
                evals_this_level += 1;
                continue;
            }

            let xp = mid + half * x;
            let xn = mid - half * x;
            if xp >= right || xn <= left {
                break;
            }

            sum += weight * (f(xp) + f(xn));
            evals_this_level += 2;
        }

        let value = sign * sum * half * h;
        let error_estimate = prev_value.map_or(f64::INFINITY, |prev| (value - prev).abs());
        total_evals += evals_this_level;
        last_value = value;
        last_error = error_estimate;

        if error_estimate < tol {
            return QuadResult {
                value,
                error_estimate,
                n_evals: total_evals,
                converged: true,
            };
        }

        prev_value = Some(value);
    }

    QuadResult {
        value: last_value,
        error_estimate: last_error,
        n_evals: total_evals,
        converged: false,
    }
}

pub const QUADRATURE_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/quadrature_foundation_freeze.json");
pub const QUADRATURE_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/quadrature_foundation_contract.json");
pub const QUADRATURE_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/quadrature_result_object_pack.json");
pub const QUADRATURE_DIAGNOSTIC_CACHE_PACK_JSON: &str =
    include_str!("../packages/quadrature_diagnostic_cache_pack.json");
pub const QUADRATURE_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/quadrature_template_bundle.json");
pub const QUADRATURE_WORKFLOW_TEMPLATES_JSON: &str =
    include_str!("../templates/quadrature_workflow_templates.json");
pub const QUADRATURE_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/quadrature_public_samples.json");
pub const QUADRATURE_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/quadrature_workspace_entry.json");
pub const QUADRATURE_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/quadrature_foundation_freeze_regression.json");

pub fn quadrature_foundation_freeze_json() -> &'static str {
    QUADRATURE_FOUNDATION_FREEZE_JSON
}

pub fn quadrature_foundation_contract_json() -> &'static str {
    QUADRATURE_FOUNDATION_CONTRACT_JSON
}

pub fn quadrature_result_object_pack_json() -> &'static str {
    QUADRATURE_RESULT_OBJECT_PACK_JSON
}

pub fn quadrature_diagnostic_cache_pack_json() -> &'static str {
    QUADRATURE_DIAGNOSTIC_CACHE_PACK_JSON
}

pub fn quadrature_template_bundle_json() -> &'static str {
    QUADRATURE_TEMPLATE_BUNDLE_JSON
}

pub fn quadrature_workflow_templates_json() -> &'static str {
    QUADRATURE_WORKFLOW_TEMPLATES_JSON
}

pub fn quadrature_public_samples_json() -> &'static str {
    QUADRATURE_PUBLIC_SAMPLES_JSON
}

pub fn quadrature_workspace_entry_json() -> &'static str {
    QUADRATURE_WORKSPACE_ENTRY_JSON
}

pub fn quadrature_acceptance_report_json() -> &'static str {
    QUADRATURE_ACCEPTANCE_REPORT_JSON
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct QuadratureFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub public_object: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct QuadratureWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct QuadratureAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub threshold_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct QuadratureWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub diagnostic_cache_pack_asset: &'static str,
    pub workflow_templates_asset: &'static str,
    pub public_samples_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub template_assets: &'static [&'static str],
}

pub const QUADRATURE_FORMAL_OBJECTS: [QuadratureFormalObject; 4] = [
    QuadratureFormalObject {
        object_id: "integration_domain_object",
        display_name: "Integration Domain Object",
        public_object: "hala.numeric.QuadratureDomainObject",
        object_kind: "domain_object",
        commitment_level: "public_mainline",
    },
    QuadratureFormalObject {
        object_id: "subinterval_tree_record",
        display_name: "Subinterval Tree Record",
        public_object: "hala.numeric.SubintervalTreeRecord",
        object_kind: "tree_record",
        commitment_level: "public_mainline",
    },
    QuadratureFormalObject {
        object_id: "error_accumulation_table",
        display_name: "Error Accumulation Table",
        public_object: "hala.numeric.ErrorAccumulationTableRecord",
        object_kind: "error_table",
        commitment_level: "public_mainline",
    },
    QuadratureFormalObject {
        object_id: "adaptive_trace_record",
        display_name: "Adaptive Trace Record",
        public_object: "hala.numeric.AdaptiveTraceRecord",
        object_kind: "trace_record",
        commitment_level: "public_mainline",
    },
];

pub const QUADRATURE_REQUIRED_WORKFLOWS: [QuadratureWorkflowContract; 3] = [
    QuadratureWorkflowContract {
        workflow_id: "numeric_object_precision_confirmation",
        display_name: "Numeric Object Precision Confirmation",
        required_objects: &["integration_domain_object", "error_accumulation_table"],
        integration_targets: &["desktop_workspace", "task_scheduler", "project_space"],
    },
    QuadratureWorkflowContract {
        workflow_id: "input_unit_normalization",
        display_name: "Input Unit Normalization",
        required_objects: &["integration_domain_object", "adaptive_trace_record"],
        integration_targets: &["desktop_workspace", "task_scheduler", "project_space"],
    },
    QuadratureWorkflowContract {
        workflow_id: "algorithm_selection_error_budgeting",
        display_name: "Algorithm Selection Error Budgeting",
        required_objects: &[
            "integration_domain_object",
            "subinterval_tree_record",
            "error_accumulation_table",
            "adaptive_trace_record",
        ],
        integration_targets: &["desktop_workspace", "task_scheduler", "project_space"],
    },
];

pub const QUADRATURE_ACCEPTANCE_GATES: [QuadratureAcceptanceGate; 3] = [
    QuadratureAcceptanceGate {
        gate_id: "quadrature_functionality_gate",
        dimension: "functional_completeness",
        metric_name: "trace_tree_error_table_population",
        threshold_text: "trace_count>=1 and tree_count>=1 and error_bucket_count>=1",
    },
    QuadratureAcceptanceGate {
        gate_id: "quadrature_numerical_stability_gate",
        dimension: "numerical_stability",
        metric_name: "converged_value_abs_tol_error_estimate",
        threshold_text: "converged=true and value_abs_tol<=1e-12 and error_estimate_max<=1e-10",
    },
    QuadratureAcceptanceGate {
        gate_id: "quadrature_performance_gate",
        dimension: "performance_ceiling",
        metric_name: "evals_subdivisions_templates",
        threshold_text: "max_evals<=2048 and max_subdivisions<=64 and template_count=2",
    },
];

pub const QUADRATURE_WORKSPACE_ENTRY: QuadratureWorkspaceEntry = QuadratureWorkspaceEntry {
    entry_id: "workspace_entry.numeric_quadrature_foundation",
    asset_path: "rsrc/hala-numeric/workspace_entry/quadrature_workspace_entry.json",
    result_object_pack_asset: "rsrc/hala-numeric/packages/quadrature_result_object_pack.json",
    diagnostic_cache_pack_asset: "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json",
    workflow_templates_asset: "rsrc/hala-numeric/templates/quadrature_workflow_templates.json",
    public_samples_asset: "rsrc/hala-numeric/public_samples/quadrature_public_samples.json",
    integration_targets: &["desktop_workspace", "task_scheduler", "project_space"],
    template_assets: &[
        "quadrature_interactive_tuning_template",
        "quadrature_regression_report_template",
    ],
};

pub fn quadrature_formal_objects() -> &'static [QuadratureFormalObject] {
    &QUADRATURE_FORMAL_OBJECTS
}

pub fn quadrature_required_workflows() -> &'static [QuadratureWorkflowContract] {
    &QUADRATURE_REQUIRED_WORKFLOWS
}

pub fn quadrature_acceptance_gates() -> &'static [QuadratureAcceptanceGate] {
    &QUADRATURE_ACCEPTANCE_GATES
}

pub fn quadrature_workspace_entry() -> &'static QuadratureWorkspaceEntry {
    &QUADRATURE_WORKSPACE_ENTRY
}

#[cfg(test)]
mod topic09_quadrature_tests {
    use super::*;

    #[test]
    fn trapezoid_x_squared() {
        let value = trapezoid(|x| x * x, 0.0, 1.0, 1000);
        assert!((value - 1.0 / 3.0).abs() < 1e-5);
    }

    #[test]
    fn simpson_x_squared() {
        let value = simpson(|x| x * x, 0.0, 1.0, 100);
        assert!((value - 1.0 / 3.0).abs() < 1e-10);
    }

    #[test]
    fn romberg_x_squared() {
        let result = romberg(|x| x * x, 0.0, 1.0, 1e-12, 10);
        assert!(result.converged);
        assert!((result.value - 1.0 / 3.0).abs() < 1e-12);
    }

    #[test]
    fn gauss_legendre_sin() {
        let value = gauss_legendre(|x| x.sin(), 0.0, PI, 10);
        assert!((value - 2.0).abs() < 1e-10);
    }

    #[test]
    fn adaptive_exp() {
        let result = adaptive(|x| x.exp(), 0.0, 1.0, &QuadOptions::default());
        assert!(result.converged);
        assert!((result.value - (1.0_f64.exp() - 1.0)).abs() < 1e-10);
    }

    #[test]
    fn adaptive_trace_probe_populates_frozen_objects() {
        let probe = execute_quadrature_foundation_probe();
        assert!(!probe.subinterval_tree.nodes.is_empty());
        assert!(!probe.error_table.buckets.is_empty());
        assert!(!probe.adaptive_trace.entries.is_empty());
        assert_eq!(probe.domain.object_id, "integration_domain_object");
        assert_eq!(probe.subinterval_tree.object_id, "subinterval_tree_record");
        assert_eq!(probe.error_table.object_id, "error_accumulation_table");
        assert_eq!(probe.adaptive_trace.object_id, "adaptive_trace_record");
    }

    #[test]
    fn adaptive_trace_probe_meets_numerical_stability_gate() {
        let probe = execute_quadrature_foundation_probe();
        let expected = (1.0 - (-50.0_f64).exp()) / 50.0;
        assert!(probe.result.converged);
        assert!((probe.result.value - expected).abs() <= 1e-12);
        assert!(probe.result.error_estimate <= 1e-10);
    }

    #[test]
    fn adaptive_trace_probe_meets_performance_gate() {
        let probe = execute_quadrature_foundation_probe();
        assert!(probe.result.n_evals <= 2048);
        assert!(probe.adaptive_trace.n_subdivisions <= 64);
        assert!(
            quadrature_workflow_templates_json()
                .matches("\"asset_id\":")
                .count()
                >= 2
        );
    }

    #[test]
    fn adaptive_trace_keeps_parent_child_topology() {
        let probe = execute_quadrature_foundation_probe();
        assert!(probe
            .subinterval_tree
            .nodes
            .iter()
            .any(|node| node.parent_id.is_some()));
        assert!(probe
            .adaptive_trace
            .entries
            .iter()
            .any(|entry| !entry.accepted));
    }

    #[test]
    fn tanh_sinh_endpoint_clustered_function() {
        let result = tanh_sinh(|x| x.sqrt(), 0.0, 1.0, 1e-10);
        assert!(result.converged);
        assert!((result.value - 2.0 / 3.0).abs() < 1e-6);
    }

    #[test]
    fn quadrature_formal_object_catalog() {
        let objects = quadrature_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "integration_domain_object"
                && object.public_object == "hala.numeric.QuadratureDomainObject"
        }));
        assert!(objects
            .iter()
            .all(|object| object.commitment_level == "public_mainline"));
    }

    #[test]
    fn quadrature_required_workflow_catalog() {
        let workflows = quadrature_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "algorithm_selection_error_budgeting"
                && workflow
                    .required_objects
                    .contains(&"subinterval_tree_record")
        }));
        assert!(workflows.iter().any(|workflow| {
            workflow.workflow_id == "numeric_object_precision_confirmation"
                && workflow
                    .required_objects
                    .contains(&"error_accumulation_table")
        }));
    }

    #[test]
    fn quadrature_acceptance_gate_catalog() {
        let gates = quadrature_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "quadrature_functionality_gate"
                && gate.threshold_text.contains("trace_count>=1")
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "quadrature_performance_gate"
                && gate.threshold_text.contains("template_count=2")
        }));
    }

    #[test]
    fn quadrature_workspace_entry_contract() {
        let entry = quadrature_workspace_entry();
        assert_eq!(
            entry.entry_id,
            "workspace_entry.numeric_quadrature_foundation"
        );
        assert!(entry
            .asset_path
            .ends_with("quadrature_workspace_entry.json"));
        assert!(entry
            .result_object_pack_asset
            .ends_with("quadrature_result_object_pack.json"));
        assert!(entry
            .diagnostic_cache_pack_asset
            .ends_with("quadrature_diagnostic_cache_pack.json"));
        assert!(entry
            .template_assets
            .contains(&"quadrature_regression_report_template"));
    }

    #[test]
    fn quadrature_assets_reference_foundation_packet_and_workspace() {
        assert!(quadrature_foundation_freeze_json()
            .contains("\"packet\": \"P1-QUADRATURE-FOUNDATION-001\""));
        assert!(quadrature_foundation_contract_json()
            .contains("\"document_id\": \"quadrature_foundation_contract\""));
        assert!(quadrature_workspace_entry_json()
            .contains("\"entry_id\": \"workspace_entry.numeric_quadrature_foundation\""));
        assert!(quadrature_acceptance_report_json()
            .contains("\"gate_id\": \"quadrature_numerical_stability_gate\""));
    }

    #[test]
    fn quadrature_assets_reference_packs_templates_and_samples() {
        assert!(quadrature_result_object_pack_json()
            .contains("\"pack_id\": \"quadrature_result_object_pack\""));
        assert!(quadrature_diagnostic_cache_pack_json()
            .contains("\"pack_id\": \"quadrature_diagnostic_cache_pack\""));
        assert!(quadrature_template_bundle_json()
            .contains("\"template_bundle\": \"quadrature_workflow_templates\""));
        assert!(quadrature_public_samples_json()
            .contains("\"sample_bundle\": \"quadrature_public_samples\""));
    }
}
