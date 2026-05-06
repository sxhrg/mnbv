//! anomaly.rs - 异常点与奇异行为检测
//! 冻结对象：异常点目录、奇异行为档案、检测策略卡、处理建议包

// ── 枚举 ────────────────────────────────────────────────────────────────────

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AnomalyType {
    None,
    Pole,
    BranchPoint,
    EssentialSingularity,
    Discontinuity,
    Oscillation,
    RemovableSingularity,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum AnomalyAction {
    Ignore,
    Subdivide,
    CauchyPV,
    Regularize,
    WarnUser,
}

// ── 数据结构 ─────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct AnomalyRecord {
    pub location: f64,
    pub anomaly_type: AnomalyType,
    pub severity: f64,
    pub left_limit: f64,
    pub right_limit: f64,
    pub jump_magnitude: f64,
    pub pole_order: i32,
    pub suggested_action: AnomalyAction,
    pub description: String,
}

#[derive(Debug, Clone)]
pub struct AnomalyDetectorConfig {
    pub n_samples: usize,
    pub threshold_inf: f64,
    pub threshold_jump: f64,
    pub oscillation_freq_thresh: f64,
    pub use_log_spacing: bool,
}

impl Default for AnomalyDetectorConfig {
    fn default() -> Self {
        Self {
            n_samples: 512,
            threshold_inf: 1e12,
            threshold_jump: 1e-3,
            oscillation_freq_thresh: 50.0,
            use_log_spacing: false,
        }
    }
}

// ── 内部工具 ─────────────────────────────────────────────────────────────────

fn make_grid(lo: f64, hi: f64, n: usize, log_spacing: bool) -> Vec<f64> {
    (0..n)
        .map(|i| {
            let t = i as f64 / (n - 1).max(1) as f64;
            if log_spacing && lo > 0.0 {
                lo * (hi / lo).powf(t)
            } else {
                lo + t * (hi - lo)
            }
        })
        .collect()
}

fn estimate_limit(f: &dyn Fn(f64) -> f64, x0: f64, side: f64, eps: f64) -> f64 {
    let v1 = f(x0 + side * eps);
    let v2 = f(x0 + side * eps * 0.5);
    2.0 * v2 - v1
}

fn estimate_pole_order(f: &dyn Fn(f64) -> f64, x0: f64, eps: f64) -> i32 {
    let h1 = eps;
    let h2 = eps * 2.0;
    let v1 = f(x0 + h1).abs().ln();
    let v2 = f(x0 + h2).abs().ln();
    let dh = h2.ln() - h1.ln();
    if dh.abs() < 1e-15 {
        return 1;
    }
    ((v1 - v2) / dh).round() as i32
}

fn magnitude(v: f64) -> f64 {
    if v.is_finite() {
        v.abs()
    } else {
        f64::INFINITY
    }
}

fn local_pole_candidate(
    f: &dyn Fn(f64) -> f64,
    x0: f64,
    half_width: f64,
    cfg: &AnomalyDetectorConfig,
) -> Option<AnomalyRecord> {
    if !x0.is_finite() || half_width <= 0.0 {
        return None;
    }

    let mid = f(x0);
    let far_left = f(x0 - half_width);
    let far_right = f(x0 + half_width);
    let near_left = f(x0 - half_width * 0.5);
    let near_right = f(x0 + half_width * 0.5);

    let mid_mag = magnitude(mid);
    let far_left_mag = magnitude(far_left);
    let far_right_mag = magnitude(far_right);
    let near_left_mag = magnitude(near_left);
    let near_right_mag = magnitude(near_right);

    let dynamic_mag_gate = (1.0 / half_width.max(1e-12)).max(1.0);
    let inner_mag = near_left_mag.min(near_right_mag);
    let outer_mag = far_left_mag.max(far_right_mag).max(1.0);
    let sign_flip =
        far_left.signum() != far_right.signum() || near_left.signum() != near_right.signum();
    let growth_left = near_left_mag / far_left_mag.max(1.0);
    let growth_right = near_right_mag / far_right_mag.max(1.0);

    let pole_like = !mid.is_finite()
        || mid_mag > cfg.threshold_inf
        || (sign_flip && far_left_mag.min(far_right_mag) > dynamic_mag_gate)
        || (sign_flip
            && inner_mag > dynamic_mag_gate * 2.0
            && growth_left > 1.5
            && growth_right > 1.5
            && inner_mag > outer_mag * 1.5);

    if !pole_like {
        return None;
    }

    let probe_eps = (half_width * 0.25).max(1e-12);
    let left = estimate_limit(f, x0, -1.0, probe_eps);
    let right = estimate_limit(f, x0, 1.0, probe_eps);
    let order = estimate_pole_order(f, x0, probe_eps);
    let severity = if mid_mag.is_infinite() || inner_mag.is_infinite() {
        1.0
    } else {
        ((inner_mag.max(mid_mag) / dynamic_mag_gate).log10() / 4.0).clamp(0.0, 1.0)
    };

    Some(AnomalyRecord {
        location: x0,
        anomaly_type: AnomalyType::Pole,
        severity,
        left_limit: left,
        right_limit: right,
        jump_magnitude: (right - left).abs(),
        pole_order: order,
        suggested_action: AnomalyAction::CauchyPV,
        description: format!("Pole of order {} at x={:.6}", order, x0),
    })
}

// ── 核心检测 ─────────────────────────────────────────────────────────────────

/// 检测极点
pub fn detect_poles(
    f: &dyn Fn(f64) -> f64,
    lo: f64,
    hi: f64,
    cfg: &AnomalyDetectorConfig,
) -> Vec<AnomalyRecord> {
    let grid = make_grid(lo, hi, cfg.n_samples, cfg.use_log_spacing);
    let mut records = Vec::new();
    for window in grid.windows(2) {
        let x0 = (window[0] + window[1]) * 0.5;
        let half_width = (window[1] - window[0]).abs() * 0.5;
        if let Some(record) = local_pole_candidate(f, x0, half_width, cfg) {
            let distinct = records.last().map_or(true, |prev: &AnomalyRecord| {
                (prev.location - record.location).abs() > half_width
            });
            if distinct {
                records.push(record);
            } else if let Some(prev) = records.last_mut() {
                if record.severity > prev.severity {
                    *prev = record;
                }
            }
        }
    }
    records
}

/// 检测间断点
pub fn detect_discontinuity(
    f: &dyn Fn(f64) -> f64,
    lo: f64,
    hi: f64,
    cfg: &AnomalyDetectorConfig,
) -> Vec<AnomalyRecord> {
    let grid = make_grid(lo, hi, cfg.n_samples, cfg.use_log_spacing);
    let vals: Vec<f64> = grid.iter().map(|&x| f(x)).collect();

    let finite_vals: Vec<f64> = vals.iter().cloned().filter(|v| v.is_finite()).collect();
    let vmax = finite_vals
        .iter()
        .cloned()
        .fold(f64::NEG_INFINITY, f64::max);
    let vmin = finite_vals.iter().cloned().fold(f64::INFINITY, f64::min);
    let range = (vmax - vmin).max(1.0);
    let thresh = cfg.threshold_jump * range;
    let jumps: Vec<f64> = vals
        .windows(2)
        .map(|pair| {
            if pair[0].is_finite() && pair[1].is_finite() {
                (pair[1] - pair[0]).abs()
            } else {
                0.0
            }
        })
        .collect();

    let mut records = Vec::new();
    for i in 1..vals.len() {
        if !vals[i].is_finite() || !vals[i - 1].is_finite() {
            continue;
        }
        let jump = jumps[i - 1];
        let prev_jump = if i > 1 { jumps[i - 2] } else { 0.0 };
        let next_jump = if i < jumps.len() { jumps[i] } else { 0.0 };
        let local_baseline = prev_jump.max(next_jump).max(thresh);
        if jump > thresh && jump > local_baseline * 8.0 {
            let x0 = (grid[i] + grid[i - 1]) * 0.5;
            let severity = (jump / thresh / 10.0).clamp(0.0, 1.0);
            records.push(AnomalyRecord {
                location: x0,
                anomaly_type: AnomalyType::Discontinuity,
                severity,
                left_limit: vals[i - 1],
                right_limit: vals[i],
                jump_magnitude: jump,
                pole_order: 0,
                suggested_action: AnomalyAction::Subdivide,
                description: format!("Jump discontinuity at x={:.6}, magnitude={:.4e}", x0, jump),
            });
        }
    }
    records
}

/// 在给定点分类奇异性
pub fn classify_singularity(f: &dyn Fn(f64) -> f64, x0: f64, epsilon: f64) -> AnomalyType {
    let eps = epsilon.max(1e-14);
    let v0 = f(x0);

    if v0.abs() > 1e10 {
        return AnomalyType::Pole;
    }

    let left = estimate_limit(f, x0, -1.0, eps);
    let right = estimate_limit(f, x0, 1.0, eps);

    if left.is_finite() && right.is_finite() {
        if (left - right).abs() < eps * 100.0 {
            if !v0.is_finite() || (v0 - left).abs() > eps * 1000.0 {
                return AnomalyType::RemovableSingularity;
            }
            return AnomalyType::None;
        }
        return AnomalyType::Discontinuity;
    }

    // 本性奇点探测：小邻域内值域极大
    let probes: Vec<f64> = (1..=20).map(|k| f(x0 + eps * k as f64 / 20.0)).collect();
    let pmax = probes.iter().cloned().fold(f64::NEG_INFINITY, f64::max);
    let pmin = probes.iter().cloned().fold(f64::INFINITY, f64::min);
    if (pmax - pmin).abs() > 1e6 {
        return AnomalyType::EssentialSingularity;
    }

    AnomalyType::None
}

/// 综合检测（极点 + 间断）
pub fn detect_all(
    f: &dyn Fn(f64) -> f64,
    lo: f64,
    hi: f64,
    cfg: &AnomalyDetectorConfig,
) -> Vec<AnomalyRecord> {
    let mut records = detect_poles(f, lo, hi, cfg);
    records.extend(detect_discontinuity(f, lo, hi, cfg));
    records.sort_by(|a, b| a.location.partial_cmp(&b.location).unwrap());
    records
}

pub fn action_hint(action: AnomalyAction) -> &'static str {
    match action {
        AnomalyAction::Ignore => "忽略此异常点，继续计算。",
        AnomalyAction::Subdivide => "细分区间以绕过奇异点。",
        AnomalyAction::CauchyPV => "使用 Cauchy 主值积分处理极点。",
        AnomalyAction::Regularize => "对函数进行正则化处理后再计算。",
        AnomalyAction::WarnUser => "向用户发出警告，结果可能不可靠。",
    }
}

// ── 测试 ─────────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_detect_pole_at_zero() {
        let f = |x: f64| 1.0 / x;
        let cfg = AnomalyDetectorConfig {
            n_samples: 256,
            ..Default::default()
        };
        let records = detect_poles(&f, -1.0, 1.0, &cfg);
        assert!(!records.is_empty(), "should detect pole near x=0");
        assert_eq!(records[0].anomaly_type, AnomalyType::Pole);
        assert!(records.iter().any(|record| record.location.abs() < 1e-6));
    }

    #[test]
    fn test_detect_discontinuity_step() {
        let f = |x: f64| if x < 0.0 { 0.0_f64 } else { 1.0_f64 };
        let cfg = AnomalyDetectorConfig {
            n_samples: 512,
            threshold_jump: 1e-4,
            ..Default::default()
        };
        let records = detect_discontinuity(&f, -1.0, 1.0, &cfg);
        assert!(!records.is_empty(), "should detect jump at x=0");
        assert_eq!(records[0].anomaly_type, AnomalyType::Discontinuity);
        assert!((records[0].jump_magnitude - 1.0).abs() < 0.1);
    }

    #[test]
    fn test_classify_none_for_smooth() {
        let f = |x: f64| x.sin();
        let t = classify_singularity(&f, 1.0, 1e-6);
        assert_eq!(t, AnomalyType::None);
    }

    #[test]
    fn test_detect_all_smooth_no_anomalies() {
        let f = |x: f64| x.cos();
        let cfg = AnomalyDetectorConfig::default();
        let records = detect_all(&f, 0.0, std::f64::consts::PI, &cfg);
        assert!(records.is_empty());
    }

    #[test]
    fn test_detect_even_order_pole_not_missed() {
        let f = |x: f64| 1.0 / (x * x);
        let cfg = AnomalyDetectorConfig {
            n_samples: 256,
            ..Default::default()
        };
        let records = detect_poles(&f, -1.0, 1.0, &cfg);
        assert!(records.iter().any(|record| {
            record.anomaly_type == AnomalyType::Pole && record.location.abs() < 1e-6
        }));
    }

    #[test]
    fn test_detect_discontinuity_no_false_positive_for_linear() {
        let f = |x: f64| 3.0 * x - 1.0;
        let cfg = AnomalyDetectorConfig::default();
        let records = detect_discontinuity(&f, -1.0, 1.0, &cfg);
        assert!(
            records.is_empty(),
            "smooth linear function should not trigger discontinuity"
        );
    }

    #[test]
    fn test_action_hints_nonempty() {
        for action in [
            AnomalyAction::Ignore,
            AnomalyAction::Subdivide,
            AnomalyAction::CauchyPV,
            AnomalyAction::Regularize,
            AnomalyAction::WarnUser,
        ] {
            assert!(!action_hint(action).is_empty());
        }
    }
}
