//! 数值微分与灵敏度估计 — 专题10
//!
//! 前向/后向/中心差分、Richardson外推、自适应微分、梯度、Hessian。

const EPS: f64 = 2.220446049250313e-16;

/// 微分结果。
#[derive(Debug, Clone)]
pub struct DiffResult {
    pub derivative: f64,
    pub error_estimate: f64,
    pub step_used: f64,
    pub order: i32,
    pub function_evals: u32,
}

/// 最优步长记录。
#[derive(Debug, Clone)]
pub struct StepRecord {
    pub optimal_h: f64,
    pub truncation_error: f64,
    pub roundoff_error: f64,
    pub total_error: f64,
    pub order: i32,
}

// ── 标量导数 ────────────────────────────────────────────────────────────────

pub fn forward(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x + h) - f(x)) / h
}

pub fn backward(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x) - f(x - h)) / h
}

pub fn central(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x + h) - f(x - h)) / (2.0 * h)
}

pub fn central_4th(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    let fp1 = f(x + h);
    let fm1 = f(x - h);
    let fp2 = f(x + 2.0 * h);
    let fm2 = f(x - 2.0 * h);
    (-fp2 + 8.0 * fp1 - 8.0 * fm1 + fm2) / (12.0 * h)
}

pub fn richardson(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    let d1 = central(f, x, h);
    let d2 = central(f, x, h * 0.5);
    (4.0 * d2 - d1) / 3.0
}

pub fn second(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x + h) - 2.0 * f(x) + f(x - h)) / (h * h)
}

pub fn second_4th(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    let fp1 = f(x + h);
    let fm1 = f(x - h);
    let fp2 = f(x + 2.0 * h);
    let fm2 = f(x - 2.0 * h);
    let f0 = f(x);
    (-fp2 + 16.0 * fp1 - 30.0 * f0 + 16.0 * fm1 - fm2) / (12.0 * h * h)
}

// ── 自适应微分 ──────────────────────────────────────────────────────────────

pub fn adaptive(f: &dyn Fn(f64) -> f64, x: f64) -> DiffResult {
    let h0 = EPS.cbrt() * x.abs().max(1.0);
    let mut best_err = f64::MAX;
    let mut best_val = 0.0;
    let mut best_h = h0;
    let mut evals = 0u32;
    let mut prev_d = central(f, x, h0);
    evals += 2;

    for k in 1..=10 {
        let h = h0 / (1 << k) as f64;
        let d = central(f, x, h);
        evals += 2;
        let rich = (4.0 * d - prev_d) / 3.0;
        let err = (rich - d).abs();
        if err < best_err {
            best_err = err;
            best_val = rich;
            best_h = h;
        }
        if err < EPS * rich.abs() * 100.0 {
            break;
        }
        prev_d = d;
    }

    DiffResult {
        derivative: best_val,
        error_estimate: best_err,
        step_used: best_h,
        order: 4,
        function_evals: evals,
    }
}

// ── 最优步长 ────────────────────────────────────────────────────────────────

pub fn optimal_step(f: &dyn Fn(f64) -> f64, x: f64, order: i32) -> StepRecord {
    let fx = f(x).abs();
    let h_opt = if order <= 2 {
        EPS.cbrt() * x.abs().max(1.0)
    } else {
        6.0e-4 * x.abs().max(1.0)
    };
    let roundoff = EPS * fx / h_opt;
    let h_test = EPS.cbrt() * x.abs().max(1.0);
    let trunc = if order <= 2 {
        h_opt * h_opt * second(f, x, h_test).abs()
    } else {
        h_opt.powi(4)
    };
    StepRecord {
        optimal_h: h_opt,
        truncation_error: trunc,
        roundoff_error: roundoff,
        total_error: roundoff + trunc,
        order,
    }
}

// ── 梯度 ────────────────────────────────────────────────────────────────────

pub fn gradient(f: &dyn Fn(&[f64]) -> f64, x: &[f64], h: f64) -> Vec<f64> {
    let n = x.len();
    let mut grad = vec![0.0; n];
    let mut xp = x.to_vec();
    for i in 0..n {
        let xi = xp[i];
        xp[i] = xi + h;
        let fp = f(&xp);
        xp[i] = xi - h;
        let fm = f(&xp);
        grad[i] = (fp - fm) / (2.0 * h);
        xp[i] = xi;
    }
    grad
}

// ── Hessian ─────────────────────────────────────────────────────────────────

pub fn hessian(f: &dyn Fn(&[f64]) -> f64, x: &[f64], h: f64) -> Vec<Vec<f64>> {
    let n = x.len();
    let mut hess = vec![vec![0.0; n]; n];
    let f0 = f(x);
    let mut xp = x.to_vec();
    for i in 0..n {
        let xi = xp[i];
        xp[i] = xi + h;
        let fp = f(&xp);
        xp[i] = xi - h;
        let fm = f(&xp);
        xp[i] = xi;
        hess[i][i] = (fp - 2.0 * f0 + fm) / (h * h);

        for j in 0..i {
            let xj = xp[j];
            xp[i] = xi + h;
            xp[j] = xj + h;
            let fpp = f(&xp);
            xp[j] = xj - h;
            let fpm = f(&xp);
            xp[i] = xi - h;
            xp[j] = xj + h;
            let fmp = f(&xp);
            xp[j] = xj - h;
            let fmm = f(&xp);
            let mixed = (fpp - fpm - fmp + fmm) / (4.0 * h * h);
            hess[i][j] = mixed;
            hess[j][i] = mixed;
            xp[i] = xi;
            xp[j] = xj;
        }
    }
    hess
}

// ── Jacobian ────────────────────────────────────────────────────────────────

pub fn jacobian(funcs: &[&dyn Fn(&[f64]) -> f64], x: &[f64], h: f64) -> Vec<Vec<f64>> {
    let m = funcs.len();
    let n = x.len();
    let mut jac = vec![vec![0.0; n]; m];
    let mut xp = x.to_vec();
    for i in 0..m {
        for j in 0..n {
            let xj = xp[j];
            xp[j] = xj + h;
            let fp = funcs[i](&xp);
            xp[j] = xj - h;
            let fm = funcs[i](&xp);
            jac[i][j] = (fp - fm) / (2.0 * h);
            xp[j] = xj;
        }
    }
    jac
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn central_x_squared() {
        let d = central(&|x| x * x, 3.0, 1e-5);
        assert!((d - 6.0).abs() < 1e-6);
    }

    #[test]
    fn central_4th_sin() {
        let d = central_4th(&|x| x.sin(), 1.0, 1e-3);
        assert!((d - 1.0_f64.cos()).abs() < 1e-10);
    }

    #[test]
    fn richardson_exp() {
        let d = richardson(&|x| x.exp(), 0.0, 1e-3);
        assert!((d - 1.0).abs() < 1e-12);
    }

    #[test]
    fn second_deriv_x_cubed() {
        let d = second(&|x| x * x * x, 2.0, 1e-4);
        assert!((d - 12.0).abs() < 1e-3);
    }

    #[test]
    fn adaptive_sin() {
        let r = adaptive(&|x| x.sin(), 0.0);
        assert!((r.derivative - 1.0).abs() < 1e-8);
    }

    #[test]
    fn gradient_quadratic() {
        let g = gradient(&|x: &[f64]| x[0] * x[0] + x[1] * x[1], &[3.0, 4.0], 1e-6);
        assert!((g[0] - 6.0).abs() < 1e-5);
        assert!((g[1] - 8.0).abs() < 1e-5);
    }

    #[test]
    fn hessian_quadratic() {
        let h = hessian(
            &|x: &[f64]| x[0] * x[0] + 2.0 * x[1] * x[1],
            &[1.0, 1.0],
            1e-4,
        );
        assert!((h[0][0] - 2.0).abs() < 1e-3);
        assert!((h[1][1] - 4.0).abs() < 1e-3);
        assert!(h[0][1].abs() < 1e-3);
    }

    #[test]
    fn hessian_mixed_quadratic() {
        let h = hessian(
            &|x: &[f64]| x[0] * x[1] + 3.0 * x[1] * x[1],
            &[2.0, -1.0],
            1e-4,
        );
        assert!(h[0][0].abs() < 1e-3);
        assert!((h[0][1] - 1.0).abs() < 1e-3);
        assert!((h[1][0] - 1.0).abs() < 1e-3);
        assert!((h[1][1] - 6.0).abs() < 1e-3);
    }

    #[test]
    fn jacobian_basic() {
        let f1: &dyn Fn(&[f64]) -> f64 = &|x: &[f64]| x[0] * x[1];
        let f2: &dyn Fn(&[f64]) -> f64 = &|x: &[f64]| x[0] + x[1];
        let j = jacobian(&[f1, f2], &[2.0, 3.0], 1e-6);
        assert!((j[0][0] - 3.0).abs() < 1e-4); // df1/dx0 = x1 = 3
        assert!((j[0][1] - 2.0).abs() < 1e-4); // df1/dx1 = x0 = 2
        assert!((j[1][0] - 1.0).abs() < 1e-4); // df2/dx0 = 1
        assert!((j[1][1] - 1.0).abs() < 1e-4); // df2/dx1 = 1
    }
}
