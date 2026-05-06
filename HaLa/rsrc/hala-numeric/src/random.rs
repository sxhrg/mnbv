//! Random sampling and Monte Carlo foundation objects for Topic 11.

use std::time::Instant;

#[derive(Debug, Clone)]
pub struct RngState {
    seed: u64,
    s: [u64; 4],
}

fn rotl(x: u64, k: u32) -> u64 {
    (x << k) | (x >> (64 - k))
}

fn splitmix64(state: &mut u64) -> u64 {
    *state = state.wrapping_add(0x9E3779B97F4A7C15);
    let mut z = *state;
    z = (z ^ (z >> 30)).wrapping_mul(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)).wrapping_mul(0x94D049BB133111EB);
    z ^ (z >> 31)
}

impl RngState {
    pub fn new(seed: u64) -> Self {
        let mut sm = seed;
        Self {
            seed,
            s: [
                splitmix64(&mut sm),
                splitmix64(&mut sm),
                splitmix64(&mut sm),
                splitmix64(&mut sm),
            ],
        }
    }

    pub fn seed(&self) -> u64 {
        self.seed
    }

    pub fn next_u64(&mut self) -> u64 {
        let result = rotl(self.s[1].wrapping_mul(5), 7).wrapping_mul(9);
        let t = self.s[1] << 17;
        self.s[2] ^= self.s[0];
        self.s[3] ^= self.s[1];
        self.s[1] ^= self.s[2];
        self.s[0] ^= self.s[3];
        self.s[2] ^= t;
        self.s[3] = rotl(self.s[3], 45);
        result
    }

    pub fn next_f64(&mut self) -> f64 {
        (self.next_u64() >> 11) as f64 * 1.1102230246251565e-16
    }

    pub fn uniform(&mut self, a: f64, b: f64) -> f64 {
        a + (b - a) * self.next_f64()
    }

    pub fn normal(&mut self, mu: f64, sigma: f64) -> f64 {
        let u1 = self.next_f64().max(1e-300);
        let u2 = self.next_f64();
        let z = (-2.0 * u1.ln()).sqrt();
        mu + sigma * z * (2.0 * core::f64::consts::PI * u2).cos()
    }

    pub fn exponential(&mut self, lambda: f64) -> f64 {
        -self.next_f64().max(1e-300).ln() / lambda
    }

    pub fn poisson(&mut self, lambda: f64) -> u32 {
        let l = (-lambda).exp();
        let mut k = 0u32;
        let mut p = 1.0;
        loop {
            k += 1;
            p *= self.next_f64();
            if p <= l {
                break;
            }
        }
        k - 1
    }

    pub fn shuffle(&mut self, arr: &mut [f64]) {
        for i in (1..arr.len()).rev() {
            let j = (self.next_u64() % (i as u64 + 1)) as usize;
            arr.swap(i, j);
        }
    }

    pub fn fill_uniform(&mut self, out: &mut [f64], a: f64, b: f64) {
        for v in out.iter_mut() {
            *v = self.uniform(a, b);
        }
    }

    pub fn fill_normal(&mut self, out: &mut [f64], mu: f64, sigma: f64) {
        for v in out.iter_mut() {
            *v = self.normal(mu, sigma);
        }
    }

    pub fn to_stream_object(&self) -> RandomStreamObject {
        let mut clone = self.clone();
        let anchor_word = clone.next_u64();
        RandomStreamObject {
            object_id: "random_stream_object",
            generator_family: "xoshiro256**",
            seed_material: self.seed,
            anchor_word,
            project_route: "hala://project/numeric/random/random_stream_object",
            data_route: "hala://data/numeric/random/random_stream_object",
            report_route: "hala://report/numeric/random/random_stream_object",
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct McResult {
    pub mean: f64,
    pub variance: f64,
    pub std_error: f64,
    pub n_samples: u64,
}

#[derive(Debug, Clone, PartialEq)]
pub struct RandomStreamObject {
    pub object_id: &'static str,
    pub generator_family: &'static str,
    pub seed_material: u64,
    pub anchor_word: u64,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct SamplingPlanTable {
    pub object_id: &'static str,
    pub dimension: usize,
    pub n_samples: u64,
    pub lower_bounds: Vec<f64>,
    pub upper_bounds: Vec<f64>,
    pub strategy: &'static str,
    pub quasi_sequence: &'static str,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct VarianceConvergencePoint {
    pub sample_count: u64,
    pub mean: f64,
    pub variance: f64,
    pub std_error: f64,
}

#[derive(Debug, Clone, PartialEq)]
pub struct VarianceConvergenceCurve {
    pub object_id: &'static str,
    pub points: Vec<VarianceConvergencePoint>,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ReproducibilityCredential {
    pub object_id: &'static str,
    pub seed_material: u64,
    pub generator_family: &'static str,
    pub anchor_word: u64,
    pub halton_anchor: Vec<f64>,
    pub replay_signature: u64,
    pub project_route: &'static str,
    pub data_route: &'static str,
    pub report_route: &'static str,
}

#[derive(Debug, Clone, PartialEq)]
pub struct RandomFoundationProbe {
    pub stream: RandomStreamObject,
    pub plan: SamplingPlanTable,
    pub curve: VarianceConvergenceCurve,
    pub credential: ReproducibilityCredential,
    pub result: McResult,
    pub elapsed_ns: u64,
    pub mean_abs_error: f64,
}

fn convergence_checkpoints(n_samples: u64) -> Vec<u64> {
    let mut checkpoints = Vec::new();
    for part in 1..=5 {
        let point = ((n_samples * part) / 5).max(1);
        if checkpoints.last().copied() != Some(point) {
            checkpoints.push(point);
        }
    }
    if checkpoints.last().copied() != Some(n_samples) {
        checkpoints.push(n_samples);
    }
    checkpoints
}

fn monte_carlo_core(
    f: &impl Fn(&[f64]) -> f64,
    dim: usize,
    n_samples: u64,
    lo: &[f64],
    hi: &[f64],
    rng: &mut RngState,
) -> (McResult, Vec<VarianceConvergencePoint>) {
    let mut volume = 1.0;
    for d in 0..dim {
        volume *= hi[d] - lo[d];
    }

    let checkpoints = convergence_checkpoints(n_samples);
    let mut checkpoint_index = 0usize;
    let mut curve_points = Vec::new();
    let mut sum = 0.0;
    let mut sum_sq = 0.0;
    let mut x = vec![0.0; dim];

    for sample_index in 1..=n_samples {
        for d in 0..dim {
            x[d] = rng.uniform(lo[d], hi[d]);
        }
        let value = f(&x);
        sum += value;
        sum_sq += value * value;

        if checkpoint_index < checkpoints.len() && sample_index == checkpoints[checkpoint_index] {
            let n = sample_index as f64;
            let mean = sum / n * volume;
            let variance = ((sum_sq / n) - (sum / n).powi(2)).max(0.0) * volume * volume;
            curve_points.push(VarianceConvergencePoint {
                sample_count: sample_index,
                mean,
                variance,
                std_error: (variance / n).sqrt(),
            });
            checkpoint_index += 1;
        }
    }

    let n = n_samples as f64;
    let mean = sum / n * volume;
    let variance = ((sum_sq / n) - (sum / n).powi(2)).max(0.0) * volume * volume;
    (
        McResult {
            mean,
            variance,
            std_error: (variance / n).sqrt(),
            n_samples,
        },
        curve_points,
    )
}

pub fn monte_carlo(
    f: impl Fn(&[f64]) -> f64,
    dim: usize,
    n_samples: u64,
    lo: &[f64],
    hi: &[f64],
    rng: &mut RngState,
) -> McResult {
    monte_carlo_core(&f, dim, n_samples, lo, hi, rng).0
}

pub fn monte_carlo_with_diagnostics(
    f: impl Fn(&[f64]) -> f64,
    dim: usize,
    n_samples: u64,
    lo: &[f64],
    hi: &[f64],
    rng: &mut RngState,
    expected_mean: f64,
) -> RandomFoundationProbe {
    let start = Instant::now();
    let stream = rng.to_stream_object();
    let plan = SamplingPlanTable {
        object_id: "sampling_plan_table",
        dimension: dim,
        n_samples,
        lower_bounds: lo.to_vec(),
        upper_bounds: hi.to_vec(),
        strategy: "monte_carlo_uniform_sampling",
        quasi_sequence: "halton_dim2_anchor",
        project_route: "hala://project/numeric/random/sampling_plan_table",
        data_route: "hala://data/numeric/random/sampling_plan_table",
        report_route: "hala://report/numeric/random/sampling_plan_table",
    };

    let (result, points) = monte_carlo_core(&f, dim, n_samples, lo, hi, rng);
    let elapsed_ns = start.elapsed().as_nanos() as u64;

    let curve = VarianceConvergenceCurve {
        object_id: "variance_convergence_curve",
        points,
        project_route: "hala://project/numeric/random/variance_convergence_curve",
        data_route: "hala://data/numeric/random/variance_convergence_curve",
        report_route: "hala://report/numeric/random/variance_convergence_curve",
    };

    let halton_anchor = halton(1, dim.min(2));
    let replay_signature = stream.anchor_word
        ^ stream.seed_material.rotate_left(17)
        ^ halton_anchor
            .iter()
            .fold(0u64, |acc, value| acc ^ value.to_bits().rotate_left(7));

    let credential = ReproducibilityCredential {
        object_id: "reproducibility_credential",
        seed_material: stream.seed_material,
        generator_family: stream.generator_family,
        anchor_word: stream.anchor_word,
        halton_anchor,
        replay_signature,
        project_route: "hala://project/numeric/random/reproducibility_credential",
        data_route: "hala://data/numeric/random/reproducibility_credential",
        report_route: "hala://report/numeric/random/reproducibility_credential",
    };

    RandomFoundationProbe {
        stream,
        plan,
        curve,
        credential,
        mean_abs_error: (result.mean - expected_mean).abs(),
        result,
        elapsed_ns,
    }
}

pub fn execute_random_foundation_probe() -> RandomFoundationProbe {
    let mut rng = RngState::new(20260325);
    monte_carlo_with_diagnostics(|x| x[0], 2, 4096, &[0.0, 0.0], &[1.0, 1.0], &mut rng, 0.5)
}

pub fn halton(index: u32, dim: usize) -> Vec<f64> {
    const PRIMES: [u32; 20] = [
        2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71,
    ];
    let d = dim.min(20);
    (0..d)
        .map(|dd| {
            let base = PRIMES[dd];
            let mut f = 1.0;
            let mut r = 0.0;
            let mut i = index;
            while i > 0 {
                f /= base as f64;
                r += f * (i % base) as f64;
                i /= base;
            }
            r
        })
        .collect()
}

pub const RANDOM_FOUNDATION_FREEZE_JSON: &str =
    include_str!("../assets/random_foundation_freeze.json");
pub const RANDOM_FOUNDATION_CONTRACT_JSON: &str =
    include_str!("../documentation/random_foundation_contract.json");
pub const RANDOM_RESULT_OBJECT_PACK_JSON: &str =
    include_str!("../packages/random_result_object_pack.json");
pub const RANDOM_PROJECT_ENGINEERING_PACKAGE_JSON: &str =
    include_str!("../packages/random_project_engineering_package.json");
pub const RANDOM_TEMPLATE_BUNDLE_JSON: &str =
    include_str!("../templates/random_template_bundle.json");
pub const RANDOM_PUBLIC_SAMPLES_JSON: &str =
    include_str!("../public_samples/random_public_samples.json");
pub const RANDOM_WORKSPACE_ENTRY_JSON: &str =
    include_str!("../workspace_entry/random_workspace_entry.json");
pub const RANDOM_REPORT_ARCHIVE_JSON: &str = include_str!("../reports/random_report_archive.json");
pub const RANDOM_ACCEPTANCE_REPORT_JSON: &str =
    include_str!("../acceptance_reports/random_foundation_freeze_regression.json");

pub fn random_foundation_freeze_json() -> &'static str {
    RANDOM_FOUNDATION_FREEZE_JSON
}

pub fn random_foundation_contract_json() -> &'static str {
    RANDOM_FOUNDATION_CONTRACT_JSON
}

pub fn random_result_object_pack_json() -> &'static str {
    RANDOM_RESULT_OBJECT_PACK_JSON
}

pub fn random_project_engineering_package_json() -> &'static str {
    RANDOM_PROJECT_ENGINEERING_PACKAGE_JSON
}

pub fn random_template_bundle_json() -> &'static str {
    RANDOM_TEMPLATE_BUNDLE_JSON
}

pub fn random_public_samples_json() -> &'static str {
    RANDOM_PUBLIC_SAMPLES_JSON
}

pub fn random_workspace_entry_json() -> &'static str {
    RANDOM_WORKSPACE_ENTRY_JSON
}

pub fn random_report_archive_json() -> &'static str {
    RANDOM_REPORT_ARCHIVE_JSON
}

pub fn random_acceptance_report_json() -> &'static str {
    RANDOM_ACCEPTANCE_REPORT_JSON
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RandomFormalObject {
    pub object_id: &'static str,
    pub display_name: &'static str,
    pub public_object: &'static str,
    pub object_kind: &'static str,
    pub commitment_level: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RandomWorkflowContract {
    pub workflow_id: &'static str,
    pub display_name: &'static str,
    pub required_objects: &'static [&'static str],
    pub integration_targets: &'static [&'static str],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RandomAcceptanceGate {
    pub gate_id: &'static str,
    pub dimension: &'static str,
    pub metric_name: &'static str,
    pub threshold_text: &'static str,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RandomWorkspaceEntry {
    pub entry_id: &'static str,
    pub asset_path: &'static str,
    pub result_object_pack_asset: &'static str,
    pub project_package_asset: &'static str,
    pub report_archive_asset: &'static str,
    pub template_bundle_asset: &'static str,
    pub public_samples_asset: &'static str,
    pub integration_targets: &'static [&'static str],
    pub template_assets: &'static [&'static str],
}

pub const RANDOM_FORMAL_OBJECTS: [RandomFormalObject; 4] = [
    RandomFormalObject {
        object_id: "random_stream_object",
        display_name: "Random Stream Object",
        public_object: "hala.numeric.RandomStream",
        object_kind: "stream_object",
        commitment_level: "public_mainline",
    },
    RandomFormalObject {
        object_id: "sampling_plan_table",
        display_name: "Sampling Plan Table",
        public_object: "sampling_plan_table",
        object_kind: "plan_table",
        commitment_level: "public_mainline",
    },
    RandomFormalObject {
        object_id: "variance_convergence_curve",
        display_name: "Variance Convergence Curve",
        public_object: "variance_convergence_curve",
        object_kind: "convergence_curve",
        commitment_level: "public_mainline",
    },
    RandomFormalObject {
        object_id: "reproducibility_credential",
        display_name: "Reproducibility Credential",
        public_object: "reproducibility_credential",
        object_kind: "credential",
        commitment_level: "public_mainline",
    },
];

pub const RANDOM_REQUIRED_WORKFLOWS: [RandomWorkflowContract; 3] = [
    RandomWorkflowContract {
        workflow_id: "algorithm_selection_error_budgeting",
        display_name: "Algorithm Selection Error Budgeting",
        required_objects: &[
            "random_stream_object",
            "sampling_plan_table",
            "variance_convergence_curve",
            "reproducibility_credential",
        ],
        integration_targets: &["project_space", "data_catalog", "report_system"],
    },
    RandomWorkflowContract {
        workflow_id: "numeric_execution_batch_dispatch",
        display_name: "Numeric Execution Batch Dispatch",
        required_objects: &[
            "random_stream_object",
            "sampling_plan_table",
            "variance_convergence_curve",
            "reproducibility_credential",
        ],
        integration_targets: &["project_space", "data_catalog", "report_system"],
    },
    RandomWorkflowContract {
        workflow_id: "result_interpretation_error_review",
        display_name: "Result Interpretation Error Review",
        required_objects: &[
            "random_stream_object",
            "sampling_plan_table",
            "variance_convergence_curve",
            "reproducibility_credential",
        ],
        integration_targets: &["project_space", "data_catalog", "report_system"],
    },
];

pub const RANDOM_ACCEPTANCE_GATES: [RandomAcceptanceGate; 3] = [
    RandomAcceptanceGate {
        gate_id: "random_performance_gate",
        dimension: "performance_ceiling",
        metric_name: "elapsed_ns",
        threshold_text: "elapsed_ns_max<=100000000",
    },
    RandomAcceptanceGate {
        gate_id: "random_memory_gate",
        dimension: "memory_envelope",
        metric_name: "curve_points_and_halton_dimension",
        threshold_text: "curve_points_max<=5 and halton_dimension_max<=2",
    },
    RandomAcceptanceGate {
        gate_id: "random_diagnostics_gate",
        dimension: "error_diagnostics",
        metric_name: "mean_abs_error_and_std_error",
        threshold_text: "mean_abs_error_max<=0.05 and std_error_max<=0.02",
    },
];

pub const RANDOM_WORKSPACE_ENTRY: RandomWorkspaceEntry = RandomWorkspaceEntry {
    entry_id: "workspace_entry.numeric_random_foundation",
    asset_path: "rsrc/hala-numeric/workspace_entry/random_workspace_entry.json",
    result_object_pack_asset: "rsrc/hala-numeric/packages/random_result_object_pack.json",
    project_package_asset: "rsrc/hala-numeric/packages/random_project_engineering_package.json",
    report_archive_asset: "rsrc/hala-numeric/reports/random_report_archive.json",
    template_bundle_asset: "rsrc/hala-numeric/templates/random_template_bundle.json",
    public_samples_asset: "rsrc/hala-numeric/public_samples/random_public_samples.json",
    integration_targets: &["project_space", "data_catalog", "report_system"],
    template_assets: &["random_batch_template", "random_report_template"],
};

pub fn random_formal_objects() -> &'static [RandomFormalObject] {
    &RANDOM_FORMAL_OBJECTS
}

pub fn random_required_workflows() -> &'static [RandomWorkflowContract] {
    &RANDOM_REQUIRED_WORKFLOWS
}

pub fn random_acceptance_gates() -> &'static [RandomAcceptanceGate] {
    &RANDOM_ACCEPTANCE_GATES
}

pub fn random_workspace_entry() -> &'static RandomWorkspaceEntry {
    &RANDOM_WORKSPACE_ENTRY
}

#[cfg(test)]
mod topic11_random_tests {
    use super::*;

    #[test]
    fn rng_deterministic() {
        let mut r1 = RngState::new(42);
        let mut r2 = RngState::new(42);
        for _ in 0..100 {
            assert_eq!(r1.next_u64(), r2.next_u64());
        }
    }

    #[test]
    fn uniform_range() {
        let mut rng = RngState::new(123);
        for _ in 0..1000 {
            let value = rng.uniform(2.0, 5.0);
            assert!(value >= 2.0 && value <= 5.0);
        }
    }

    #[test]
    fn normal_mean() {
        let mut rng = RngState::new(456);
        let mut sum = 0.0;
        let n = 10_000;
        for _ in 0..n {
            sum += rng.normal(0.0, 1.0);
        }
        assert!((sum / n as f64).abs() < 0.1);
    }

    #[test]
    fn monte_carlo_unit_square() {
        let mut rng = RngState::new(789);
        let result = monte_carlo(|_| 1.0, 2, 10_000, &[0.0, 0.0], &[1.0, 1.0], &mut rng);
        assert!((result.mean - 1.0).abs() < 0.1);
    }

    #[test]
    fn halton_range() {
        for i in 1..100 {
            for value in halton(i, 3) {
                assert!((0.0..1.0).contains(&value));
            }
        }
    }

    #[test]
    fn shuffle_preserves_elements() {
        let mut rng = RngState::new(111);
        let mut arr = vec![1.0, 2.0, 3.0, 4.0, 5.0];
        rng.shuffle(&mut arr);
        arr.sort_by(|a, b| a.partial_cmp(b).unwrap());
        assert_eq!(arr, vec![1.0, 2.0, 3.0, 4.0, 5.0]);
    }

    #[test]
    fn random_foundation_probe_populates_frozen_objects() {
        let probe = execute_random_foundation_probe();
        assert_eq!(probe.stream.object_id, "random_stream_object");
        assert_eq!(probe.plan.object_id, "sampling_plan_table");
        assert_eq!(probe.curve.object_id, "variance_convergence_curve");
        assert_eq!(probe.credential.object_id, "reproducibility_credential");
        assert!(!probe.curve.points.is_empty());
    }

    #[test]
    fn random_foundation_probe_meets_performance_gate() {
        let probe = execute_random_foundation_probe();
        assert!(probe.elapsed_ns <= 100_000_000);
    }

    #[test]
    fn random_foundation_probe_meets_memory_gate() {
        let probe = execute_random_foundation_probe();
        assert!(probe.curve.points.len() <= 5);
        assert!(probe.credential.halton_anchor.len() <= 2);
    }

    #[test]
    fn random_foundation_probe_meets_diagnostics_gate() {
        let probe = execute_random_foundation_probe();
        assert!(probe.mean_abs_error <= 0.05);
        assert!(probe.result.std_error <= 0.02);
    }

    #[test]
    fn reproducibility_credential_is_stable_for_same_seed() {
        let probe_a = execute_random_foundation_probe();
        let probe_b = execute_random_foundation_probe();
        assert_eq!(
            probe_a.credential.replay_signature,
            probe_b.credential.replay_signature
        );
        assert_eq!(probe_a.stream.anchor_word, probe_b.stream.anchor_word);
    }

    #[test]
    fn random_formal_object_catalog() {
        let objects = random_formal_objects();
        assert_eq!(objects.len(), 4);
        assert!(objects.iter().any(|object| {
            object.object_id == "random_stream_object"
                && object.public_object == "hala.numeric.RandomStream"
        }));
        assert!(objects
            .iter()
            .all(|object| object.commitment_level == "public_mainline"));
    }

    #[test]
    fn random_required_workflow_catalog() {
        let workflows = random_required_workflows();
        assert_eq!(workflows.len(), 3);
        assert!(workflows.iter().all(|workflow| workflow
            .required_objects
            .contains(&"reproducibility_credential")));
        assert!(workflows
            .iter()
            .any(|workflow| workflow.workflow_id == "numeric_execution_batch_dispatch"));
    }

    #[test]
    fn random_acceptance_gate_catalog() {
        let gates = random_acceptance_gates();
        assert_eq!(gates.len(), 3);
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "random_memory_gate"
                && gate.threshold_text.contains("curve_points_max<=5")
        }));
        assert!(gates.iter().any(|gate| {
            gate.gate_id == "random_diagnostics_gate"
                && gate.threshold_text.contains("std_error_max<=0.02")
        }));
    }

    #[test]
    fn random_workspace_entry_contract() {
        let entry = random_workspace_entry();
        assert_eq!(entry.entry_id, "workspace_entry.numeric_random_foundation");
        assert!(entry.asset_path.ends_with("random_workspace_entry.json"));
        assert!(entry
            .result_object_pack_asset
            .ends_with("random_result_object_pack.json"));
        assert!(entry
            .project_package_asset
            .ends_with("random_project_engineering_package.json"));
        assert!(entry
            .report_archive_asset
            .ends_with("random_report_archive.json"));
        assert!(entry.template_assets.contains(&"random_report_template"));
    }

    #[test]
    fn random_assets_reference_foundation_packet_and_workspace() {
        assert!(
            random_foundation_freeze_json().contains("\"packet\": \"P1-RANDOM-FOUNDATION-001\"")
        );
        assert!(random_foundation_contract_json()
            .contains("\"document_id\": \"random_foundation_contract\""));
        assert!(random_workspace_entry_json()
            .contains("\"entry_id\": \"workspace_entry.numeric_random_foundation\""));
        assert!(
            random_acceptance_report_json().contains("\"gate_id\": \"random_diagnostics_gate\"")
        );
    }

    #[test]
    fn random_assets_reference_packages_templates_and_samples() {
        assert!(
            random_result_object_pack_json().contains("\"pack_id\": \"random_result_object_pack\"")
        );
        assert!(random_project_engineering_package_json()
            .contains("\"package_id\": \"project_package.random_foundation\""));
        assert!(random_template_bundle_json()
            .contains("\"template_bundle\": \"random_template_bundle\""));
        assert!(
            random_public_samples_json().contains("\"sample_bundle\": \"random_public_samples\"")
        );
        assert!(random_report_archive_json()
            .contains("\"archive_id\": \"report_archive.random_foundation\""));
    }
}
