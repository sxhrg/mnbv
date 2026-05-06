//! Rule-based algorithm auto-selection for hala-numeric.

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ProblemType {
    RootFinding,
    Integration,
    ODE,
    Interpolation,
    Optimization,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SmoothnessClass {
    Analytic,
    CInf,
    CK,
    Lipschitz,
    Discontinuous,
}

#[derive(Debug, Clone)]
pub struct ProblemParams {
    pub problem_type: ProblemType,
    pub dimension: usize,
    pub domain_lo: f64,
    pub domain_hi: f64,
    pub tol: f64,
    pub is_stiff: bool,
    pub smoothness: SmoothnessClass,
    pub has_singularities: bool,
    pub is_periodic: bool,
    pub budget_ms: f64,
}

impl ProblemParams {
    pub fn default_for(problem_type: ProblemType) -> Self {
        Self {
            problem_type,
            dimension: 1,
            domain_lo: 0.0,
            domain_hi: 1.0,
            tol: 1e-8,
            is_stiff: false,
            smoothness: SmoothnessClass::Analytic,
            has_singularities: false,
            is_periodic: false,
            budget_ms: 0.0,
        }
    }
}

#[derive(Debug, Clone)]
pub struct AlgorithmCandidate {
    pub name: &'static str,
    pub family: &'static str,
    pub expected_cost: f64,
    pub expected_accuracy: f64,
    pub score: f64,
    pub rank: usize,
    pub constraints: &'static str,
    pub notes: &'static str,
}

#[derive(Debug, Clone)]
pub struct AutoSelectReport {
    pub candidates: Vec<AlgorithmCandidate>,
    pub best_index: i32,
    pub reasoning: String,
    pub problem: ProblemParams,
}

struct Rule {
    name: &'static str,
    family: &'static str,
    expected_cost: f64,
    expected_accuracy: f64,
    constraints: &'static str,
    notes: &'static str,
    score_fn: fn(&ProblemParams) -> f64,
}

fn root_finding_rules() -> Vec<Rule> {
    vec![
        Rule {
            name: "brentq",
            family: "rootfind",
            expected_cost: 1.0,
            expected_accuracy: 52.0,
            constraints: "continuous function with a sign-changing bracket",
            notes: "robust bracketed root finder",
            score_fn: |p| {
                let mut s = 0.8f64;
                if p.smoothness == SmoothnessClass::Discontinuous {
                    s -= 0.4;
                }
                if p.has_singularities {
                    s -= 0.2;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "newton_raphson",
            family: "rootfind",
            expected_cost: 0.6,
            expected_accuracy: 52.0,
            constraints: "requires derivative information and a good initial guess",
            notes: "fast local convergence for smooth problems",
            score_fn: |p| {
                let mut s = 0.7f64;
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.2;
                }
                if p.smoothness == SmoothnessClass::Discontinuous {
                    s = 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "bisection",
            family: "rootfind",
            expected_cost: 2.0,
            expected_accuracy: 48.0,
            constraints: "continuous function with a sign-changing bracket",
            notes: "slow but maximally stable",
            score_fn: |p| {
                let mut s = 0.5f64;
                if p.has_singularities {
                    s += 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
    ]
}

fn integration_rules() -> Vec<Rule> {
    vec![
        Rule {
            name: "gauss_kronrod_g7k15",
            family: "quadrature",
            expected_cost: 1.0,
            expected_accuracy: 50.0,
            constraints: "smooth integrand",
            notes: "adaptive Gauss-Kronrod default",
            score_fn: |p| {
                let mut s = 0.85f64;
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.1;
                }
                if p.has_singularities {
                    s -= 0.3;
                }
                if p.is_periodic {
                    s -= 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "clenshaw_curtis",
            family: "quadrature",
            expected_cost: 1.2,
            expected_accuracy: 50.0,
            constraints: "smooth function on a finite interval",
            notes: "strong for periodic and Chebyshev-friendly integrands",
            score_fn: |p| {
                let mut s = 0.7f64;
                if p.is_periodic {
                    s += 0.25;
                }
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "gauss_legendre_n32",
            family: "quadrature",
            expected_cost: 0.5,
            expected_accuracy: 45.0,
            constraints: "analytic function at fixed precision",
            notes: "fast fixed-order quadrature",
            score_fn: |p| {
                let mut s = 0.6f64;
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.2;
                }
                if p.has_singularities {
                    s -= 0.4;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "tanh_sinh",
            family: "quadrature",
            expected_cost: 1.5,
            expected_accuracy: 50.0,
            constraints: "endpoint singularities or sharp boundary layers",
            notes: "best fit for singular endpoint behavior",
            score_fn: |p| {
                let mut s = 0.5f64;
                if p.has_singularities {
                    s += 0.4;
                }
                s.clamp(0.0, 1.0)
            },
        },
    ]
}

fn ode_rules() -> Vec<Rule> {
    vec![
        Rule {
            name: "dopri5",
            family: "ode",
            expected_cost: 1.0,
            expected_accuracy: 45.0,
            constraints: "non-stiff ODE systems",
            notes: "Dormand-Prince RK45 default for non-stiff problems",
            score_fn: |p| {
                let mut s = 0.8f64;
                if p.is_stiff {
                    s -= 0.5;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "radau_iia",
            family: "ode",
            expected_cost: 3.0,
            expected_accuracy: 50.0,
            constraints: "stiff ODE systems",
            notes: "implicit Radau method for stiff dynamics",
            score_fn: |p| {
                let mut s = 0.5f64;
                if p.is_stiff {
                    s += 0.45;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "bdf_adams",
            family: "ode",
            expected_cost: 2.0,
            expected_accuracy: 48.0,
            constraints: "moderately stiff or long-horizon problems",
            notes: "multi-step compromise between stiff and non-stiff regimes",
            score_fn: |p| {
                let mut s = 0.6f64;
                if p.is_stiff {
                    s += 0.2;
                }
                s.clamp(0.0, 1.0)
            },
        },
    ]
}

fn interpolation_rules() -> Vec<Rule> {
    vec![
        Rule {
            name: "cubic_spline",
            family: "interpolation",
            expected_cost: 1.0,
            expected_accuracy: 40.0,
            constraints: "smooth sampled data",
            notes: "general-purpose cubic spline",
            score_fn: |p| {
                let mut s = 0.8f64;
                if p.smoothness == SmoothnessClass::Discontinuous {
                    s -= 0.4;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "barycentric_rational",
            family: "interpolation",
            expected_cost: 1.5,
            expected_accuracy: 50.0,
            constraints: "analytic or very smooth functions",
            notes: "high-accuracy rational interpolation",
            score_fn: |p| {
                let mut s = 0.65f64;
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.25;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "pchip",
            family: "interpolation",
            expected_cost: 0.8,
            expected_accuracy: 35.0,
            constraints: "shape-preserving monotone data",
            notes: "preserves shape and avoids overshoot",
            score_fn: |p| {
                let mut s = 0.6f64;
                if p.has_singularities {
                    s += 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
    ]
}

fn optimization_rules() -> Vec<Rule> {
    vec![
        Rule {
            name: "lbfgs",
            family: "optimization",
            expected_cost: 1.0,
            expected_accuracy: 45.0,
            constraints: "smooth objective, especially in high dimensions",
            notes: "default for smooth high-dimensional optimization",
            score_fn: |p| {
                let mut s = 0.75f64;
                if p.dimension > 10 {
                    s += 0.15;
                }
                if p.smoothness == SmoothnessClass::Analytic {
                    s += 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "nelder_mead",
            family: "optimization",
            expected_cost: 2.0,
            expected_accuracy: 35.0,
            constraints: "derivative-free low-dimensional search",
            notes: "simplex method for non-smooth low-dimensional problems",
            score_fn: |p| {
                let mut s = 0.6f64;
                if p.dimension <= 5 {
                    s += 0.2;
                }
                if p.smoothness == SmoothnessClass::Discontinuous {
                    s += 0.1;
                }
                s.clamp(0.0, 1.0)
            },
        },
        Rule {
            name: "golden_section",
            family: "optimization",
            expected_cost: 0.8,
            expected_accuracy: 48.0,
            constraints: "one-dimensional unimodal objective",
            notes: "precise one-dimensional search",
            score_fn: |p| {
                let mut s = 0.4f64;
                if p.dimension == 1 {
                    s += 0.5;
                }
                s.clamp(0.0, 1.0)
            },
        },
    ]
}

fn get_rules(problem_type: ProblemType) -> Vec<Rule> {
    match problem_type {
        ProblemType::RootFinding => root_finding_rules(),
        ProblemType::Integration => integration_rules(),
        ProblemType::ODE => ode_rules(),
        ProblemType::Interpolation => interpolation_rules(),
        ProblemType::Optimization => optimization_rules(),
    }
}

fn adjusted_score(rule: &Rule, params: &ProblemParams) -> f64 {
    let raw_score = (rule.score_fn)(params);
    let cost_penalty = if params.budget_ms > 0.0 && rule.expected_cost > 2.0 {
        0.1
    } else {
        0.0
    };
    let acc_bonus = if params.tol < 1e-10 {
        (rule.expected_accuracy - 40.0).max(0.0) / 100.0
    } else {
        0.0
    };

    (raw_score + acc_bonus - cost_penalty).clamp(0.0, 1.0)
}

fn candidate_from_rule(rule: &Rule, params: &ProblemParams) -> AlgorithmCandidate {
    AlgorithmCandidate {
        name: rule.name,
        family: rule.family,
        expected_cost: rule.expected_cost,
        expected_accuracy: rule.expected_accuracy,
        score: adjusted_score(rule, params),
        rank: 0,
        constraints: rule.constraints,
        notes: rule.notes,
    }
}

fn rank_candidates(candidates: &mut [AlgorithmCandidate]) {
    candidates.sort_by(|lhs, rhs| {
        rhs.score
            .partial_cmp(&lhs.score)
            .unwrap_or(std::cmp::Ordering::Equal)
            .then_with(|| {
                lhs.expected_cost
                    .partial_cmp(&rhs.expected_cost)
                    .unwrap_or(std::cmp::Ordering::Equal)
            })
            .then_with(|| lhs.name.cmp(rhs.name))
    });

    for (index, candidate) in candidates.iter_mut().enumerate() {
        candidate.rank = index + 1;
    }
}

fn build_report(
    mut candidates: Vec<AlgorithmCandidate>,
    params: &ProblemParams,
) -> AutoSelectReport {
    rank_candidates(&mut candidates);

    let best_index = if candidates.is_empty() { -1 } else { 0 };
    let reasoning = if let Some(best) = candidates.first() {
        format!(
            "recommend {} (score={:.2}); {}; dim={}, stiff={}, smooth={:?}, sing={}",
            best.name,
            best.score,
            best.notes,
            params.dimension,
            params.is_stiff,
            params.smoothness,
            params.has_singularities,
        )
    } else {
        "no recommendation".to_string()
    };

    AutoSelectReport {
        candidates,
        best_index,
        reasoning,
        problem: params.clone(),
    }
}

pub fn auto_select(params: &ProblemParams) -> AutoSelectReport {
    let rules = get_rules(params.problem_type);
    let candidates = rules
        .iter()
        .map(|rule| candidate_from_rule(rule, params))
        .collect();
    build_report(candidates, params)
}

pub fn best_algorithm(params: &ProblemParams) -> &'static str {
    let report = auto_select(params);
    if report.best_index < 0 {
        "none"
    } else {
        report.candidates[report.best_index as usize].name
    }
}

pub fn score_candidate(algo_name: &str, params: &ProblemParams) -> f64 {
    let rules = get_rules(params.problem_type);
    rules
        .iter()
        .find(|rule| rule.name == algo_name)
        .map(|rule| adjusted_score(rule, params))
        .unwrap_or(0.0)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_integration_analytic_recommends_gk() {
        let p = ProblemParams::default_for(ProblemType::Integration);
        let report = auto_select(&p);
        assert!(!report.candidates.is_empty());
        assert_eq!(report.candidates[0].name, "gauss_kronrod_g7k15");
    }

    #[test]
    fn test_integration_singular_recommends_tanh_sinh() {
        let p = ProblemParams {
            has_singularities: true,
            ..ProblemParams::default_for(ProblemType::Integration)
        };
        let report = auto_select(&p);
        assert_eq!(report.candidates[0].name, "tanh_sinh");
    }

    #[test]
    fn test_ode_stiff_recommends_radau() {
        let p = ProblemParams {
            is_stiff: true,
            ..ProblemParams::default_for(ProblemType::ODE)
        };
        let report = auto_select(&p);
        assert_eq!(report.candidates[0].name, "radau_iia");
    }

    #[test]
    fn test_ode_nonstiff_recommends_dopri5() {
        let p = ProblemParams::default_for(ProblemType::ODE);
        let report = auto_select(&p);
        assert_eq!(report.candidates[0].name, "dopri5");
    }

    #[test]
    fn test_optimization_1d_recommends_golden() {
        let p = ProblemParams {
            dimension: 1,
            ..ProblemParams::default_for(ProblemType::Optimization)
        };
        let report = auto_select(&p);
        assert_eq!(report.candidates[0].name, "golden_section");
    }

    #[test]
    fn test_rootfind_analytic_recommends_newton_raphson() {
        let p = ProblemParams::default_for(ProblemType::RootFinding);
        let report = auto_select(&p);
        assert_eq!(report.best_index, 0);
        assert_eq!(
            report.candidates[report.best_index as usize].name,
            "newton_raphson"
        );
        assert_eq!(best_algorithm(&p), "newton_raphson");
    }

    #[test]
    fn test_rootfind_discontinuous_recommends_bisection() {
        let p = ProblemParams {
            smoothness: SmoothnessClass::Discontinuous,
            ..ProblemParams::default_for(ProblemType::RootFinding)
        };
        let report = auto_select(&p);
        assert_eq!(report.candidates[0].name, "bisection");
    }

    #[test]
    fn test_score_candidate_matches_adjusted_report_score() {
        let p = ProblemParams {
            is_stiff: true,
            tol: 1e-12,
            budget_ms: 1.0,
            ..ProblemParams::default_for(ProblemType::ODE)
        };
        let report = auto_select(&p);
        let candidate = report
            .candidates
            .iter()
            .find(|candidate| candidate.name == "radau_iia")
            .expect("radau_iia candidate should exist");
        let score = score_candidate("radau_iia", &p);
        assert!((score - candidate.score).abs() < f64::EPSILON);
    }

    #[test]
    fn test_ranks_assigned() {
        let p = ProblemParams::default_for(ProblemType::Interpolation);
        let report = auto_select(&p);
        for (index, candidate) in report.candidates.iter().enumerate() {
            assert_eq!(candidate.rank, index + 1);
        }
    }

    #[test]
    fn test_empty_report_uses_negative_best_index() {
        let p = ProblemParams::default_for(ProblemType::Integration);
        let report = build_report(Vec::new(), &p);
        assert!(report.candidates.is_empty());
        assert_eq!(report.best_index, -1);
        assert_eq!(report.reasoning, "no recommendation");
    }
}
