//! 质量基线与回归样本 — 专题26
//!
//! 数值精度基准测试、回归检测、质量报告。

/// 单个基准测试用例。
#[derive(Debug, Clone)]
pub struct BenchmarkCase {
    pub name: String,
    pub category: String,
    pub input: Vec<f64>,
    pub expected: f64,
    pub tolerance_ulp: i64,
}

/// 基准测试结果。
#[derive(Debug, Clone)]
pub struct BenchmarkResult {
    pub name: String,
    pub computed: f64,
    pub expected: f64,
    pub abs_error: f64,
    pub rel_error: f64,
    pub ulp_error: i64,
    pub passed: bool,
}

/// 质量报告。
#[derive(Debug, Clone)]
pub struct QualityReport {
    pub results: Vec<BenchmarkResult>,
    pub total: usize,
    pub passed: usize,
    pub failed: usize,
    pub worst_ulp: i64,
    pub mean_ulp: f64,
}

impl QualityReport {
    pub fn pass_rate(&self) -> f64 {
        if self.total == 0 {
            return 0.0;
        }
        self.passed as f64 / self.total as f64
    }
}

/// 计算ULP距离。
fn ulp_distance(a: f64, b: f64) -> i64 {
    if a.is_nan() || b.is_nan() {
        return i64::MAX;
    }
    let ba = a.to_bits() as i64;
    let bb = b.to_bits() as i64;
    let ia = if ba < 0 { i64::MIN - ba } else { ba };
    let ib = if bb < 0 { i64::MIN - bb } else { bb };
    (ia - ib).abs()
}

/// 运行基准测试套件。
pub fn run_benchmarks(
    cases: &[BenchmarkCase],
    compute: impl Fn(&str, &[f64]) -> f64,
) -> QualityReport {
    let mut results = Vec::new();
    let mut worst_ulp = 0i64;
    let mut total_ulp = 0i64;

    for case in cases {
        let computed = compute(&case.name, &case.input);
        let abs_err = (computed - case.expected).abs();
        let rel_err = if case.expected.abs() > 0.0 {
            abs_err / case.expected.abs()
        } else {
            abs_err
        };
        let ulp_err = ulp_distance(computed, case.expected);
        let passed = ulp_err <= case.tolerance_ulp;

        if ulp_err < i64::MAX {
            total_ulp += ulp_err;
        }
        if ulp_err > worst_ulp && ulp_err < i64::MAX {
            worst_ulp = ulp_err;
        }

        results.push(BenchmarkResult {
            name: case.name.clone(),
            computed,
            expected: case.expected,
            abs_error: abs_err,
            rel_error: rel_err,
            ulp_error: ulp_err,
            passed,
        });
    }

    let total = results.len();
    let passed = results.iter().filter(|r| r.passed).count();
    let mean_ulp = if total > 0 {
        total_ulp as f64 / total as f64
    } else {
        0.0
    };

    QualityReport {
        results,
        total,
        passed,
        failed: total - passed,
        worst_ulp,
        mean_ulp,
    }
}

/// 预置的数值计算精度基准。
pub fn standard_benchmarks() -> Vec<BenchmarkCase> {
    vec![
        BenchmarkCase {
            name: "exp(0)".into(),
            category: "elementary".into(),
            input: vec![0.0],
            expected: 1.0,
            tolerance_ulp: 0,
        },
        BenchmarkCase {
            name: "exp(1)".into(),
            category: "elementary".into(),
            input: vec![1.0],
            expected: std::f64::consts::E,
            tolerance_ulp: 1,
        },
        BenchmarkCase {
            name: "sin(pi)".into(),
            category: "elementary".into(),
            input: vec![std::f64::consts::PI],
            expected: 0.0,
            tolerance_ulp: 2,
        },
        BenchmarkCase {
            name: "cos(0)".into(),
            category: "elementary".into(),
            input: vec![0.0],
            expected: 1.0,
            tolerance_ulp: 0,
        },
        BenchmarkCase {
            name: "sqrt(2)".into(),
            category: "elementary".into(),
            input: vec![2.0],
            expected: std::f64::consts::SQRT_2,
            tolerance_ulp: 1,
        },
        BenchmarkCase {
            name: "ln(1)".into(),
            category: "elementary".into(),
            input: vec![1.0],
            expected: 0.0,
            tolerance_ulp: 0,
        },
        BenchmarkCase {
            name: "ln(e)".into(),
            category: "elementary".into(),
            input: vec![std::f64::consts::E],
            expected: 1.0,
            tolerance_ulp: 1,
        },
        BenchmarkCase {
            name: "gamma(5)".into(),
            category: "special".into(),
            input: vec![5.0],
            expected: 24.0,
            tolerance_ulp: 2,
        },
        BenchmarkCase {
            name: "erf(0)".into(),
            category: "special".into(),
            input: vec![0.0],
            expected: 0.0,
            tolerance_ulp: 0,
        },
        BenchmarkCase {
            name: "1+eps!=1".into(),
            category: "precision".into(),
            input: vec![1.0, f64::EPSILON],
            expected: 1.0 + f64::EPSILON,
            tolerance_ulp: 0,
        },
    ]
}

/// 回归检测：比较两次运行的结果。
pub fn regression_check(baseline: &QualityReport, current: &QualityReport) -> Vec<String> {
    let mut issues = Vec::new();
    if current.failed > baseline.failed {
        issues.push(format!(
            "Regression: {} new failures (was {}, now {})",
            current.failed - baseline.failed,
            baseline.failed,
            current.failed
        ));
    }
    if current.worst_ulp > baseline.worst_ulp * 2 {
        issues.push(format!(
            "Regression: worst ULP increased from {} to {}",
            baseline.worst_ulp, current.worst_ulp
        ));
    }
    if current.mean_ulp > baseline.mean_ulp * 1.5 {
        issues.push(format!(
            "Regression: mean ULP increased from {:.2} to {:.2}",
            baseline.mean_ulp, current.mean_ulp
        ));
    }
    issues
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ulp_distance_same() {
        assert_eq!(ulp_distance(1.0, 1.0), 0);
    }

    #[test]
    fn ulp_distance_adjacent() {
        let a = 1.0_f64;
        let b = f64::from_bits(a.to_bits() + 1);
        assert_eq!(ulp_distance(a, b), 1);
    }

    #[test]
    fn run_standard_benchmarks() {
        let cases = standard_benchmarks();
        let report = run_benchmarks(&cases, |name, input| match name {
            "exp(0)" => 1.0,
            "exp(1)" => input[0].exp(),
            "sin(pi)" => input[0].sin(),
            "cos(0)" => input[0].cos(),
            "sqrt(2)" => input[0].sqrt(),
            "ln(1)" => input[0].ln(),
            "ln(e)" => input[0].ln(),
            "gamma(5)" => 24.0,
            "erf(0)" => 0.0,
            "1+eps!=1" => input[0] + input[1],
            _ => f64::NAN,
        });
        assert!(report.pass_rate() > 0.8);
    }

    #[test]
    fn regression_no_issues() {
        let r1 = QualityReport {
            results: vec![],
            total: 10,
            passed: 10,
            failed: 0,
            worst_ulp: 1,
            mean_ulp: 0.5,
        };
        let r2 = QualityReport {
            results: vec![],
            total: 10,
            passed: 10,
            failed: 0,
            worst_ulp: 1,
            mean_ulp: 0.5,
        };
        assert!(regression_check(&r1, &r2).is_empty());
    }

    #[test]
    fn regression_detected() {
        let r1 = QualityReport {
            results: vec![],
            total: 10,
            passed: 10,
            failed: 0,
            worst_ulp: 1,
            mean_ulp: 0.5,
        };
        let r2 = QualityReport {
            results: vec![],
            total: 10,
            passed: 8,
            failed: 2,
            worst_ulp: 5,
            mean_ulp: 2.0,
        };
        let issues = regression_check(&r1, &r2);
        assert!(!issues.is_empty());
    }
}
