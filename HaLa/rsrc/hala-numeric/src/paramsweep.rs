//! paramsweep.rs - 大规模参数扫描
//! 冻结对象：扫描计划表、参数网格对象、结果矩阵、收敛地图

// ── 枚举 ────────────────────────────────────────────────────────────────────

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum GridSpacing {
    Uniform,
    Log,
    Custom,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ParallelStrategy {
    Serial,
    Thread,
    Simd,
}

// ── 数据结构 ─────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct ParamAxis {
    pub name: String,
    pub lo: f64,
    pub hi: f64,
    pub n_steps: usize,
    pub spacing: GridSpacing,
    pub custom_points: Option<Vec<f64>>,
}

impl ParamAxis {
    pub fn uniform(name: &str, lo: f64, hi: f64, n_steps: usize) -> Self {
        Self {
            name: name.to_string(),
            lo,
            hi,
            n_steps,
            spacing: GridSpacing::Uniform,
            custom_points: None,
        }
    }

    pub fn log(name: &str, lo: f64, hi: f64, n_steps: usize) -> Self {
        Self {
            name: name.to_string(),
            lo,
            hi,
            n_steps,
            spacing: GridSpacing::Log,
            custom_points: None,
        }
    }

    pub fn custom(name: &str, points: Vec<f64>) -> Self {
        let lo = points.iter().cloned().fold(f64::INFINITY, f64::min);
        let hi = points.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
        let n = points.len();
        Self {
            name: name.to_string(),
            lo,
            hi,
            n_steps: n,
            spacing: GridSpacing::Custom,
            custom_points: Some(points),
        }
    }

    /// 生成该轴的点列
    pub fn points(&self) -> Vec<f64> {
        match self.spacing {
            GridSpacing::Custom => self.custom_points.clone().unwrap_or_default(),
            GridSpacing::Log => {
                let n = self.n_steps.max(2);
                (0..n)
                    .map(|i| {
                        let t = i as f64 / (n - 1) as f64;
                        self.lo * (self.hi / self.lo).powf(t)
                    })
                    .collect()
            }
            GridSpacing::Uniform => {
                let n = self.n_steps.max(2);
                (0..n)
                    .map(|i| {
                        let t = i as f64 / (n - 1) as f64;
                        self.lo + t * (self.hi - self.lo)
                    })
                    .collect()
            }
        }
    }
}

#[derive(Debug, Clone)]
pub struct SweepPlan {
    pub axes: Vec<ParamAxis>,
    pub parallel: ParallelStrategy,
    pub n_threads: usize,
    pub timeout_ms: f64,
    pub store_all: bool,
}

impl SweepPlan {
    pub fn new(axes: Vec<ParamAxis>) -> Self {
        Self {
            axes,
            parallel: ParallelStrategy::Serial,
            n_threads: 1,
            timeout_ms: 0.0,
            store_all: true,
        }
    }

    /// 总点数（各轴点数之积）
    pub fn total_points(&self) -> usize {
        self.axes.iter().map(|a| a.n_steps).product()
    }
}

#[derive(Debug, Clone)]
pub struct ParameterGrid {
    /// shape: [n_points * n_axes]，行主序
    pub coords: Vec<f64>,
    pub n_points: usize,
    pub n_axes: usize,
    pub shape: Vec<usize>,
}

impl ParameterGrid {
    /// 从 SweepPlan 生成完整笛卡尔积网格
    pub fn from_plan(plan: &SweepPlan) -> Self {
        let axis_points: Vec<Vec<f64>> = plan.axes.iter().map(|a| a.points()).collect();
        let shape: Vec<usize> = axis_points.iter().map(|p| p.len()).collect();
        let n_axes = axis_points.len();
        let n_points: usize = shape.iter().product();
        let mut coords = vec![0.0f64; n_points * n_axes];

        for pt_idx in 0..n_points {
            let mut rem = pt_idx;
            for ax in (0..n_axes).rev() {
                let idx = rem % shape[ax];
                rem /= shape[ax];
                coords[pt_idx * n_axes + ax] = axis_points[ax][idx];
            }
        }

        Self {
            coords,
            n_points,
            n_axes,
            shape,
        }
    }

    pub fn point(&self, i: usize) -> &[f64] {
        &self.coords[i * self.n_axes..(i + 1) * self.n_axes]
    }
}

#[derive(Debug, Clone)]
pub struct SweepResult {
    pub values: Vec<f64>,
    pub errors: Option<Vec<f64>>,
    pub converged: Option<Vec<bool>>,
    pub n_points: usize,
    pub elapsed_ms: f64,
    pub n_failed: usize,
}

impl SweepResult {
    pub fn new(n_points: usize) -> Self {
        Self {
            values: vec![f64::NAN; n_points],
            errors: None,
            converged: None,
            n_points,
            elapsed_ms: 0.0,
            n_failed: 0,
        }
    }
}

// ── 扫描函数 ─────────────────────────────────────────────────────────────────

/// 一维扫描
pub fn sweep_1d<F>(f: F, axis: &ParamAxis, parallel: ParallelStrategy) -> SweepResult
where
    F: Fn(&[f64]) -> f64 + Send + Sync,
{
    let _ = parallel; // Serial 实现，parallel 参数保留接口
    let pts = axis.points();
    let n = pts.len();
    let t0 = std::time::Instant::now();
    let mut result = SweepResult::new(n);

    for (i, &x) in pts.iter().enumerate() {
        let v = f(&[x]);
        result.values[i] = v;
        if !v.is_finite() {
            result.n_failed += 1;
        }
    }

    result.elapsed_ms = t0.elapsed().as_secs_f64() * 1000.0;
    result
}

/// 二维扫描
pub fn sweep_2d<F>(
    f: F,
    axis0: &ParamAxis,
    axis1: &ParamAxis,
    parallel: ParallelStrategy,
) -> SweepResult
where
    F: Fn(&[f64]) -> f64 + Send + Sync,
{
    let plan = SweepPlan::new(vec![axis0.clone(), axis1.clone()]);
    sweep_nd(f, &plan, parallel)
}

/// N 维扫描（通用）
pub fn sweep_nd<F>(f: F, plan: &SweepPlan, _parallel: ParallelStrategy) -> SweepResult
where
    F: Fn(&[f64]) -> f64 + Send + Sync,
{
    let grid = ParameterGrid::from_plan(plan);
    let n = grid.n_points;
    let t0 = std::time::Instant::now();
    let mut result = SweepResult::new(n);

    for i in 0..n {
        let pt = grid.point(i);
        let v = f(pt);
        result.values[i] = v;
        if !v.is_finite() {
            result.n_failed += 1;
        }
    }

    result.elapsed_ms = t0.elapsed().as_secs_f64() * 1000.0;
    result
}

/// 收敛率（收敛点占比）
pub fn convergence_rate(result: &SweepResult) -> f64 {
    if result.n_points == 0 {
        return 0.0;
    }
    match &result.converged {
        Some(conv) => conv.iter().filter(|&&c| c).count() as f64 / result.n_points as f64,
        None => {
            let finite = result.values.iter().filter(|v| v.is_finite()).count();
            finite as f64 / result.n_points as f64
        }
    }
}

// ── 测试 ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_uniform_axis_points() {
        let ax = ParamAxis::uniform("x", 0.0, 1.0, 5);
        let pts = ax.points();
        assert_eq!(pts.len(), 5);
        assert!((pts[0] - 0.0).abs() < 1e-12);
        assert!((pts[4] - 1.0).abs() < 1e-12);
        assert!((pts[2] - 0.5).abs() < 1e-12);
    }

    #[test]
    fn test_log_axis_points() {
        let ax = ParamAxis::log("x", 1.0, 100.0, 3);
        let pts = ax.points();
        assert_eq!(pts.len(), 3);
        assert!((pts[0] - 1.0).abs() < 1e-10);
        assert!((pts[2] - 100.0).abs() < 1e-10);
        assert!((pts[1] - 10.0).abs() < 1e-8); // geometric mean
    }

    #[test]
    fn test_sweep_1d_sin() {
        let ax = ParamAxis::uniform("x", 0.0, std::f64::consts::PI, 100);
        let result = sweep_1d(|p| p[0].sin(), &ax, ParallelStrategy::Serial);
        assert_eq!(result.n_points, 100);
        assert_eq!(result.n_failed, 0);
        assert!((result.values[50] - (std::f64::consts::PI * 50.0 / 99.0).sin()).abs() < 1e-10);
    }

    #[test]
    fn test_sweep_2d_shape() {
        let ax0 = ParamAxis::uniform("x", 0.0, 1.0, 4);
        let ax1 = ParamAxis::uniform("y", 0.0, 1.0, 3);
        let result = sweep_2d(|p| p[0] + p[1], &ax0, &ax1, ParallelStrategy::Serial);
        assert_eq!(result.n_points, 12);
    }

    #[test]
    fn test_sweep_nd_product() {
        let plan = SweepPlan::new(vec![
            ParamAxis::uniform("a", 0.0, 1.0, 3),
            ParamAxis::uniform("b", 0.0, 1.0, 4),
            ParamAxis::uniform("c", 0.0, 1.0, 2),
        ]);
        assert_eq!(plan.total_points(), 24);
        let result = sweep_nd(|p| p[0] * p[1] * p[2], &plan, ParallelStrategy::Serial);
        assert_eq!(result.n_points, 24);
    }

    #[test]
    fn test_convergence_rate_all_finite() {
        let ax = ParamAxis::uniform("x", 1.0, 2.0, 10);
        let result = sweep_1d(|p| p[0].sqrt(), &ax, ParallelStrategy::Serial);
        assert!((convergence_rate(&result) - 1.0).abs() < 1e-10);
    }

    #[test]
    fn test_convergence_rate_with_nan() {
        let ax = ParamAxis::uniform("x", -1.0, 1.0, 10);
        let result = sweep_1d(
            |p| if p[0] < 0.0 { f64::NAN } else { p[0] },
            &ax,
            ParallelStrategy::Serial,
        );
        let rate = convergence_rate(&result);
        assert!(rate > 0.0 && rate < 1.0);
    }

    #[test]
    fn test_parameter_grid_coords() {
        let plan = SweepPlan::new(vec![
            ParamAxis::uniform("x", 0.0, 1.0, 2),
            ParamAxis::uniform("y", 0.0, 1.0, 2),
        ]);
        let grid = ParameterGrid::from_plan(&plan);
        assert_eq!(grid.n_points, 4);
        // 检查所有点都在范围内
        for i in 0..4 {
            let pt = grid.point(i);
            assert!(pt[0] >= 0.0 && pt[0] <= 1.0);
            assert!(pt[1] >= 0.0 && pt[1] <= 1.0);
        }
    }
}
