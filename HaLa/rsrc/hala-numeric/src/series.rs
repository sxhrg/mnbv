//! 序列、级数与收敛控制 — 专题12
//!
//! 直接求和、Aitken加速、Wynn epsilon算法、Euler变换、收敛性检验。

/// 级数求和状态。
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SeriesStatus {
    Converged,
    MaxTerms,
    Diverged,
    Oscillating,
}

/// 级数求和结果。
#[derive(Debug, Clone)]
pub struct SeriesResult {
    pub partial_sum: f64,
    pub last_term: f64,
    pub error_estimate: f64,
    pub terms_used: u64,
    pub status: SeriesStatus,
}

/// 加速方法。
#[derive(Debug, Clone, Copy)]
pub enum AccelMethod {
    None,
    Aitken,
    Epsilon,
}

// ── 直接求和 ────────────────────────────────────────────────────────────────

pub fn sum_series(
    term: impl Fn(i64) -> f64,
    n_start: i64,
    max_terms: i64,
    tol: f64,
) -> SeriesResult {
    let mut sum = 0.0;
    let mut last = 0.0;
    for n in n_start..n_start + max_terms {
        let t = term(n);
        sum += t;
        last = t;
        if t.abs() < tol * (1.0 + sum.abs()) {
            return SeriesResult {
                partial_sum: sum,
                last_term: last,
                error_estimate: t.abs(),
                terms_used: (n - n_start + 1) as u64,
                status: SeriesStatus::Converged,
            };
        }
    }
    SeriesResult {
        partial_sum: sum,
        last_term: last,
        error_estimate: last.abs(),
        terms_used: max_terms as u64,
        status: SeriesStatus::MaxTerms,
    }
}

pub fn sum_alternating(abs_term: impl Fn(i64) -> f64, max_terms: i64, tol: f64) -> SeriesResult {
    let mut sum = 0.0;
    let mut sign = 1.0;
    let mut last = 0.0;
    for n in 0..max_terms {
        let t = sign * abs_term(n);
        sum += t;
        last = t;
        sign = -sign;
        if t.abs() < tol {
            return SeriesResult {
                partial_sum: sum,
                last_term: last,
                error_estimate: t.abs(),
                terms_used: (n + 1) as u64,
                status: SeriesStatus::Converged,
            };
        }
    }
    SeriesResult {
        partial_sum: sum,
        last_term: last,
        error_estimate: last.abs(),
        terms_used: max_terms as u64,
        status: SeriesStatus::MaxTerms,
    }
}

// ── 收敛加速 ────────────────────────────────────────────────────────────────

/// Aitken delta-squared加速。
pub fn aitken(s0: f64, s1: f64, s2: f64) -> f64 {
    let d1 = s1 - s0;
    let d2 = s2 - s1;
    let dd = d2 - d1;
    if dd.abs() < 1e-300 {
        return s2;
    }
    s0 - d1 * d1 / dd
}

/// Wynn epsilon算法。
pub fn wynn_epsilon(sums: &[f64]) -> f64 {
    let n = sums.len().min(64);
    if n < 3 {
        return *sums.last().unwrap_or(&0.0);
    }
    let mut current: Vec<f64> = sums[..n].to_vec();
    let mut best = *current.last().unwrap_or(&0.0);

    while current.len() >= 3 {
        let mut next = Vec::with_capacity(current.len() - 2);
        for window in current.windows(3) {
            let candidate = aitken(window[0], window[1], window[2]);
            if candidate.is_finite() {
                next.push(candidate);
            }
        }
        if next.is_empty() {
            break;
        }
        best = next[0];
        if next
            .iter()
            .all(|value| (*value - best).abs() < 1e-12 * (1.0 + best.abs()))
        {
            return best;
        }
        current = next;
    }

    best
}

/// 对部分和序列应用加速。
pub fn accelerate(partial_sums: &[f64], method: AccelMethod) -> f64 {
    match method {
        AccelMethod::None => *partial_sums.last().unwrap_or(&0.0),
        AccelMethod::Aitken => {
            let n = partial_sums.len();
            if n < 3 {
                return *partial_sums.last().unwrap_or(&0.0);
            }
            aitken(
                partial_sums[n - 3],
                partial_sums[n - 2],
                partial_sums[n - 1],
            )
        }
        AccelMethod::Epsilon => wynn_epsilon(partial_sums),
    }
}

// ── 常用级数 ────────────────────────────────────────────────────────────────

pub fn exp_series(x: f64, max_terms: usize, tol: f64) -> f64 {
    let mut sum = 1.0;
    let mut term = 1.0;
    for n in 1..=max_terms {
        term *= x / n as f64;
        sum += term;
        if term.abs() < tol * sum.abs() {
            break;
        }
    }
    sum
}

pub fn sin_series(x: f64, max_terms: usize, tol: f64) -> f64 {
    let mut sum = x;
    let mut term = x;
    let x2 = x * x;
    for n in 1..=max_terms {
        term *= -x2 / ((2 * n) * (2 * n + 1)) as f64;
        sum += term;
        if term.abs() < tol * sum.abs() {
            break;
        }
    }
    sum
}

pub fn cos_series(x: f64, max_terms: usize, tol: f64) -> f64 {
    let mut sum = 1.0;
    let mut term = 1.0;
    let x2 = x * x;
    for n in 1..=max_terms {
        term *= -x2 / ((2 * n - 1) * (2 * n)) as f64;
        sum += term;
        if term.abs() < tol * sum.abs() {
            break;
        }
    }
    sum
}

pub fn ln1p_series(x: f64, max_terms: usize, tol: f64) -> f64 {
    let mut sum = 0.0;
    let mut xn = x;
    for n in 1..=max_terms {
        sum += xn / n as f64;
        xn *= -x;
        if (xn / (n + 1) as f64).abs() < tol * sum.abs() {
            break;
        }
    }
    sum
}

// ── 收敛性检验 ──────────────────────────────────────────────────────────────

/// 比值检验：返回1=收敛, 0=不确定, -1=发散。
pub fn ratio_test(term: impl Fn(i64) -> f64, n_start: i64, n_check: i32) -> i32 {
    let mut prev = term(n_start).abs();
    let mut ratio_sum = 0.0;
    let mut count = 0;
    for i in 1..=n_check {
        let curr = term(n_start + i as i64).abs();
        if prev > 1e-300 {
            ratio_sum += curr / prev;
            count += 1;
        }
        prev = curr;
    }
    if count == 0 {
        return 0;
    }
    let avg = ratio_sum / count as f64;
    if avg < 0.99 {
        1
    } else if avg > 1.01 {
        -1
    } else {
        0
    }
}

/// 根值检验。
pub fn root_test(term: impl Fn(i64) -> f64, n_start: i64, n_check: i32) -> i32 {
    let mut max_root = 0.0_f64;
    for i in 0..n_check {
        let n = n_start + i as i64;
        let an = term(n).abs();
        if an > 0.0 && n > 0 {
            let root = an.powf(1.0 / n as f64);
            if root > max_root {
                max_root = root;
            }
        }
    }
    if max_root < 0.99 {
        1
    } else if max_root > 1.01 {
        -1
    } else {
        0
    }
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sum_geometric() {
        // sum 1/2^n = 2
        let r = sum_series(|n| 0.5_f64.powi(n as i32), 0, 100, 1e-15);
        assert_eq!(r.status, SeriesStatus::Converged);
        assert!((r.partial_sum - 2.0).abs() < 1e-12);
    }

    #[test]
    fn sum_alternating_ln2() {
        // ln(2) = 1 - 1/2 + 1/3 - 1/4 + ...
        let r = sum_alternating(|n| 1.0 / (n + 1) as f64, 10000, 1e-10);
        assert!((r.partial_sum - 2.0_f64.ln()).abs() < 1e-4);
    }

    #[test]
    fn aitken_acceleration() {
        // Partial sums of geometric series 1 + 1/2 + 1/4 + ...
        let s0 = 1.0;
        let s1 = 1.5;
        let s2 = 1.75;
        let acc = aitken(s0, s1, s2);
        assert!((acc - 2.0).abs() < 1e-10);
    }

    #[test]
    fn wynn_epsilon_geometric() {
        let sums: Vec<f64> = (0..8)
            .map(|n| (0..=n).map(|k| 0.5_f64.powi(k)).sum())
            .collect();
        let result = wynn_epsilon(&sums);
        assert!((result - 2.0).abs() < 1e-8);
    }

    #[test]
    fn exp_series_e() {
        let e = exp_series(1.0, 30, 1e-16);
        assert!((e - core::f64::consts::E).abs() < 1e-14);
    }

    #[test]
    fn sin_series_pi_half() {
        let v = sin_series(core::f64::consts::FRAC_PI_2, 20, 1e-16);
        assert!((v - 1.0).abs() < 1e-14);
    }

    #[test]
    fn ratio_test_convergent() {
        // 1/n! converges
        assert_eq!(
            ratio_test(
                |n| {
                    let mut f = 1.0;
                    for i in 1..=n {
                        f *= i as f64;
                    }
                    1.0 / f
                },
                1,
                10
            ),
            1
        );
    }

    #[test]
    fn ratio_test_divergent() {
        // n! diverges
        assert_eq!(
            ratio_test(
                |n| {
                    let mut f = 1.0;
                    for i in 1..=n {
                        f *= i as f64;
                    }
                    f
                },
                1,
                10
            ),
            -1
        );
    }
}
