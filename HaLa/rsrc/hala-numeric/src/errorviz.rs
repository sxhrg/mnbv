//! errorviz.rs - 结果解释与误差可视化
//! 冻结对象：误差地图、收敛曲线数据、精度热图数据、诊断摘要

// ── 数据结构 ─────────────────────────────────────────────────────────────────

/// 误差地图：参数空间上的误差分布
#[derive(Debug, Clone)]
pub struct ErrorMap {
    pub param_values: Vec<f64>,
    pub error_values: Vec<f64>,
    pub param_lo: f64,
    pub param_hi: f64,
    pub error_min: f64,
    pub error_max: f64,
    pub error_mean: f64,
    pub param_name: String,
    pub error_label: String,
}

impl ErrorMap {
    pub fn new(param_values: Vec<f64>, error_values: Vec<f64>) -> Self {
        assert_eq!(param_values.len(), error_values.len());
        let finite: Vec<f64> = error_values
            .iter()
            .cloned()
            .filter(|v| v.is_finite())
            .collect();
        let error_min = finite.iter().cloned().fold(f64::INFINITY, f64::min);
        let error_max = finite.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
        let error_mean = if finite.is_empty() {
            f64::NAN
        } else {
            finite.iter().sum::<f64>() / finite.len() as f64
        };
        let param_lo = param_values.iter().cloned().fold(f64::INFINITY, f64::min);
        let param_hi = param_values
            .iter()
            .cloned()
            .fold(f64::NEG_INFINITY, f64::max);
        Self {
            param_lo,
            param_hi,
            error_min,
            error_max,
            error_mean,
            param_values,
            error_values,
            param_name: "param".to_string(),
            error_label: "error".to_string(),
        }
    }

    pub fn with_names(mut self, param_name: &str, error_label: &str) -> Self {
        self.param_name = param_name.to_string();
        self.error_label = error_label.to_string();
        self
    }

    /// 返回误差最大的参数值
    pub fn worst_param(&self) -> f64 {
        self.param_values
            .iter()
            .cloned()
            .zip(self.error_values.iter().cloned())
            .filter(|(_, e)| e.is_finite())
            .max_by(|a, b| a.1.partial_cmp(&b.1).unwrap())
            .map(|(p, _)| p)
            .unwrap_or(f64::NAN)
    }
}

/// 收敛曲线：迭代次数 vs 误差
#[derive(Debug, Clone)]
pub struct ConvergenceCurve {
    pub iterations: Vec<usize>,
    pub errors: Vec<f64>,
    pub final_error: f64,
    pub converged: bool,
    pub iter_at_convergence: Option<usize>,
    pub convergence_rate: f64,
}

impl ConvergenceCurve {
    pub fn new(iterations: Vec<usize>, errors: Vec<f64>, tol: f64) -> Self {
        assert_eq!(iterations.len(), errors.len());
        let final_error = errors.last().cloned().unwrap_or(f64::NAN);
        let converged = final_error.is_finite() && final_error <= tol;
        let iter_at_convergence = errors
            .iter()
            .zip(iterations.iter())
            .find(|(&e, _)| e.is_finite() && e <= tol)
            .map(|(_, &it)| it);
        let convergence_rate = estimate_convergence_order(&errors);
        Self {
            iterations,
            errors,
            final_error,
            converged,
            iter_at_convergence,
            convergence_rate,
        }
    }
}

/// 二维精度热图
#[derive(Debug, Clone)]
pub struct PrecisionHeatmap {
    /// shape: [n_rows * n_cols]，行主序
    pub values: Vec<f64>,
    pub n_rows: usize,
    pub n_cols: usize,
    pub axis0_lo: f64,
    pub axis0_hi: f64,
    pub axis1_lo: f64,
    pub axis1_hi: f64,
    pub axis0_name: String,
    pub axis1_name: String,
    pub vmin: f64,
    pub vmax: f64,
}

impl PrecisionHeatmap {
    pub fn new(values: Vec<f64>, n_rows: usize, n_cols: usize) -> Self {
        assert_eq!(values.len(), n_rows * n_cols);
        let finite: Vec<f64> = values.iter().cloned().filter(|v| v.is_finite()).collect();
        let vmin = finite.iter().cloned().fold(f64::INFINITY, f64::min);
        let vmax = finite.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
        Self {
            values,
            n_rows,
            n_cols,
            axis0_lo: 0.0,
            axis0_hi: 1.0,
            axis1_lo: 0.0,
            axis1_hi: 1.0,
            axis0_name: "axis0".to_string(),
            axis1_name: "axis1".to_string(),
            vmin,
            vmax,
        }
    }

    pub fn get(&self, row: usize, col: usize) -> f64 {
        self.values[row * self.n_cols + col]
    }

    /// 返回精度最差的 (row, col)
    pub fn worst_cell(&self) -> (usize, usize) {
        let (idx, _) = self
            .values
            .iter()
            .enumerate()
            .filter(|(_, v)| v.is_finite())
            .max_by(|a, b| a.1.partial_cmp(b.1).unwrap())
            .unwrap_or((0, &0.0));
        (idx / self.n_cols, idx % self.n_cols)
    }
}

/// 诊断摘要
#[derive(Debug, Clone)]
pub struct DiagnosticSummary {
    pub n_total: usize,
    pub n_converged: usize,
    pub n_failed: usize,
    pub error_max: f64,
    pub error_mean: f64,
    pub error_median: f64,
    pub error_p95: f64,
    pub failure_rate: f64,
    pub mean_iterations: f64,
    pub total_elapsed_ms: f64,
    pub algorithm_name: String,
    pub problem_description: String,
}

impl DiagnosticSummary {
    pub fn to_report(&self) -> String {
        format!(
            "DiagnosticSummary[{}]\n  total={}, converged={}, failed={} (rate={:.1}%)\n  error: max={:.3e}, mean={:.3e}, median={:.3e}, p95={:.3e}\n  mean_iter={:.1}, elapsed={:.2}ms\n  problem: {}",
            self.algorithm_name,
            self.n_total, self.n_converged, self.n_failed,
            self.failure_rate * 100.0,
            self.error_max, self.error_mean, self.error_median, self.error_p95,
            self.mean_iterations, self.total_elapsed_ms,
            self.problem_description,
        )
    }
}

// ── 核心函数 ─────────────────────────────────────────────────────────────────

/// 估计收敛阶（对 log(e_n) vs n 做线性回归）
pub fn estimate_convergence_order(errors: &[f64]) -> f64 {
    let log_errs: Vec<f64> = errors
        .iter()
        .cloned()
        .filter(|e| e.is_finite() && *e > 0.0)
        .map(|e| e.ln())
        .collect();
    let n = log_errs.len();
    if n < 2 {
        return 1.0;
    }

    let xs: Vec<f64> = (0..n).map(|i| i as f64).collect();
    let xm = xs.iter().sum::<f64>() / n as f64;
    let ym = log_errs.iter().sum::<f64>() / n as f64;
    let num: f64 = xs
        .iter()
        .zip(log_errs.iter())
        .map(|(&x, &y)| (x - xm) * (y - ym))
        .sum();
    let den: f64 = xs.iter().map(|&x| (x - xm).powi(2)).sum();
    if den.abs() < 1e-15 {
        return 1.0;
    }
    // 斜率为负（误差递减），取绝对值作为收敛阶估计
    (-num / den).max(0.0)
}

/// 计算百分位数（需要排序副本）
fn percentile(data: &[f64], p: f64) -> f64 {
    if data.is_empty() {
        return f64::NAN;
    }
    let mut sorted: Vec<f64> = data.iter().cloned().filter(|v| v.is_finite()).collect();
    sorted.sort_by(|a, b| a.partial_cmp(b).unwrap());
    if sorted.is_empty() {
        return f64::NAN;
    }
    let idx = ((p / 100.0) * (sorted.len() - 1) as f64).round() as usize;
    sorted[idx.min(sorted.len() - 1)]
}

/// 计算诊断摘要
pub fn compute_summary(
    errors: &[f64],
    converged: Option<&[bool]>,
    iters: Option<&[usize]>,
    algo_name: &str,
    problem_desc: &str,
    elapsed_ms: f64,
) -> DiagnosticSummary {
    let n_total = errors.len();
    let n_converged = converged
        .map(|c| c.iter().filter(|&&v| v).count())
        .unwrap_or_else(|| errors.iter().filter(|e| e.is_finite()).count());
    let n_failed = n_total - n_converged;
    let failure_rate = if n_total == 0 {
        0.0
    } else {
        n_failed as f64 / n_total as f64
    };

    let finite: Vec<f64> = errors.iter().cloned().filter(|v| v.is_finite()).collect();
    let error_max = finite.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
    let error_mean = if finite.is_empty() {
        f64::NAN
    } else {
        finite.iter().sum::<f64>() / finite.len() as f64
    };
    let error_median = percentile(&finite, 50.0);
    let error_p95 = percentile(&finite, 95.0);

    let mean_iterations = iters
        .map(|it| {
            if it.is_empty() {
                0.0
            } else {
                it.iter().sum::<usize>() as f64 / it.len() as f64
            }
        })
        .unwrap_or(0.0);

    DiagnosticSummary {
        n_total,
        n_converged,
        n_failed,
        error_max,
        error_mean,
        error_median,
        error_p95,
        failure_rate,
        mean_iterations,
        total_elapsed_ms: elapsed_ms,
        algorithm_name: algo_name.to_string(),
        problem_description: problem_desc.to_string(),
    }
}

/// 从误差+参数序列构建误差地图
pub fn build_error_map(params: Vec<f64>, errors: Vec<f64>, param_name: &str) -> ErrorMap {
    ErrorMap::new(params, errors).with_names(param_name, "absolute_error")
}

/// 从误差序列构建收敛曲线
pub fn build_convergence_curve(errors: Vec<f64>, tol: f64) -> ConvergenceCurve {
    let iters: Vec<usize> = (0..errors.len()).collect();
    ConvergenceCurve::new(iters, errors, tol)
}

// ── 测试 ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_error_map_stats() {
        let params = vec![0.0, 0.5, 1.0];
        let errors = vec![1e-3, 1e-6, 1e-9];
        let map = ErrorMap::new(params, errors);
        assert!((map.error_max - 1e-3).abs() < 1e-15);
        assert!((map.error_min - 1e-9).abs() < 1e-21);
        assert!(map.error_mean > 0.0);
    }

    #[test]
    fn test_error_map_worst_param() {
        let params = vec![0.0, 0.5, 1.0];
        let errors = vec![1e-3, 1e-6, 1e-9];
        let map = ErrorMap::new(params, errors);
        assert!((map.worst_param() - 0.0).abs() < 1e-12);
    }

    #[test]
    fn test_convergence_curve_detected() {
        let errors = vec![1.0, 0.1, 0.01, 0.001, 1e-4, 1e-5];
        let curve = build_convergence_curve(errors, 1e-4);
        assert!(curve.converged);
        assert!(curve.iter_at_convergence.is_some());
        assert!(curve.convergence_rate > 0.5);
    }

    #[test]
    fn test_convergence_curve_not_converged() {
        let errors = vec![1.0, 0.9, 0.8, 0.7];
        let curve = build_convergence_curve(errors, 1e-8);
        assert!(!curve.converged);
    }

    #[test]
    fn test_precision_heatmap() {
        let vals: Vec<f64> = (0..9).map(|i| i as f64 * 1e-3).collect();
        let hm = PrecisionHeatmap::new(vals, 3, 3);
        assert!((hm.vmin - 0.0).abs() < 1e-15);
        assert!((hm.vmax - 8e-3).abs() < 1e-15);
        let (r, c) = hm.worst_cell();
        assert_eq!((r, c), (2, 2));
    }

    #[test]
    fn test_diagnostic_summary() {
        let errors = vec![1e-6, 2e-6, 3e-6, 1e-3, f64::NAN];
        let conv = vec![true, true, true, false, false];
        let iters = vec![10usize, 12, 8, 50, 100];
        let s = compute_summary(
            &errors,
            Some(&conv),
            Some(&iters),
            "test_algo",
            "unit test",
            42.0,
        );
        assert_eq!(s.n_total, 5);
        assert_eq!(s.n_converged, 3);
        assert_eq!(s.n_failed, 2);
        assert!((s.failure_rate - 0.4).abs() < 1e-10);
        assert!((s.total_elapsed_ms - 42.0).abs() < 1e-10);
    }

    #[test]
    fn test_summary_report_string() {
        let errors = vec![1e-6, 2e-6];
        let s = compute_summary(&errors, None, None, "algo", "desc", 1.0);
        let report = s.to_report();
        assert!(report.contains("algo"));
        assert!(report.contains("total=2"));
    }

    #[test]
    fn test_estimate_convergence_order_linear() {
        // 线性收敛：e_n = 0.5^n
        let errors: Vec<f64> = (0..10).map(|n| 0.5_f64.powi(n)).collect();
        let order = estimate_convergence_order(&errors);
        assert!(order > 0.3, "order={}", order);
    }
}
