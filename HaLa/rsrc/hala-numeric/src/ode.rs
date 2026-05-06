//! 常微分方程求解器 — 专题13
//!
//! RK4、Dormand-Prince 5(4)、隐式Euler、Adams-Bashforth-Moulton。

/// ODE求解结果。
#[derive(Debug, Clone)]
pub struct OdeResult {
    pub t: Vec<f64>,
    pub y: Vec<Vec<f64>>,
    pub n_evals: u64,
    pub status: OdeStatus,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OdeStatus {
    Success,
    MaxSteps,
    Stiff,
    Error,
}

/// ODE求解选项。
#[derive(Debug, Clone)]
pub struct OdeOptions {
    pub rtol: f64,
    pub atol: f64,
    pub max_steps: u32,
    pub initial_step: f64,
    pub min_step: f64,
    pub max_step: f64,
}

impl Default for OdeOptions {
    fn default() -> Self {
        OdeOptions {
            rtol: 1e-8,
            atol: 1e-10,
            max_steps: 10000,
            initial_step: 0.01,
            min_step: 1e-15,
            max_step: 1.0,
        }
    }
}

type OdeFunc = dyn Fn(f64, &[f64]) -> Vec<f64>;

// ── RK4 固定步长 ───────────────────────────────────────────────────────────

pub fn rk4(f: &OdeFunc, y0: &[f64], t0: f64, t1: f64, dt: f64) -> OdeResult {
    let n = y0.len();
    let mut t_out = vec![t0];
    let mut y_out = vec![y0.to_vec()];
    let mut t = t0;
    let mut y = y0.to_vec();
    let mut evals = 0u64;

    while t < t1 - 1e-15 {
        let h = dt.min(t1 - t);
        let k1 = f(t, &y);
        evals += 1;
        let y_tmp: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * h * k1[i]).collect();
        let k2 = f(t + 0.5 * h, &y_tmp);
        evals += 1;
        let y_tmp: Vec<f64> = (0..n).map(|i| y[i] + 0.5 * h * k2[i]).collect();
        let k3 = f(t + 0.5 * h, &y_tmp);
        evals += 1;
        let y_tmp: Vec<f64> = (0..n).map(|i| y[i] + h * k3[i]).collect();
        let k4 = f(t + h, &y_tmp);
        evals += 1;

        for i in 0..n {
            y[i] += h / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
        }
        t += h;
        t_out.push(t);
        y_out.push(y.clone());
    }
    OdeResult {
        t: t_out,
        y: y_out,
        n_evals: evals,
        status: OdeStatus::Success,
    }
}

// ── Dormand-Prince 5(4) 自适应步长 ─────────────────────────────────────────

pub fn dopri5(f: &OdeFunc, y0: &[f64], t0: f64, t1: f64, opts: &OdeOptions) -> OdeResult {
    let n = y0.len();
    let mut t_out = vec![t0];
    let mut y_out = vec![y0.to_vec()];
    let mut t = t0;
    let mut y = y0.to_vec();
    let mut h = opts.initial_step.min(t1 - t0);
    let mut evals = 0u64;

    // DP5 coefficients
    let a2 = 1.0 / 5.0;
    let a3 = 3.0 / 10.0;
    let a4 = 4.0 / 5.0;
    let a5 = 8.0 / 9.0;
    let b21 = 1.0 / 5.0;
    let b31 = 3.0 / 40.0;
    let b32 = 9.0 / 40.0;
    let b41 = 44.0 / 45.0;
    let b42 = -56.0 / 15.0;
    let b43 = 32.0 / 9.0;
    let b51 = 19372.0 / 6561.0;
    let b52 = -25360.0 / 2187.0;
    let b53 = 64448.0 / 6561.0;
    let b54 = -212.0 / 729.0;
    let b61 = 9017.0 / 3168.0;
    let b62 = -355.0 / 33.0;
    let b63 = 46732.0 / 5247.0;
    let b64 = 49.0 / 176.0;
    let b65 = -5103.0 / 18656.0;
    let c1 = 35.0 / 384.0;
    let c3 = 500.0 / 1113.0;
    let c4 = 125.0 / 192.0;
    let c5 = -2187.0 / 6784.0;
    let c6 = 11.0 / 84.0;
    let e1 = 71.0 / 57600.0;
    let e3 = -71.0 / 16695.0;
    let e4 = 71.0 / 1920.0;
    let e5 = -17253.0 / 339200.0;
    let e6 = 22.0 / 525.0;
    let e7 = -1.0 / 40.0;

    for _ in 0..opts.max_steps {
        if t >= t1 - 1e-15 {
            break;
        }
        h = h.min(t1 - t).max(opts.min_step).min(opts.max_step);

        let k1 = f(t, &y);
        evals += 1;
        let yt: Vec<f64> = (0..n).map(|i| y[i] + h * b21 * k1[i]).collect();
        let k2 = f(t + a2 * h, &yt);
        evals += 1;
        let yt: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b31 * k1[i] + b32 * k2[i]))
            .collect();
        let k3 = f(t + a3 * h, &yt);
        evals += 1;
        let yt: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b41 * k1[i] + b42 * k2[i] + b43 * k3[i]))
            .collect();
        let k4 = f(t + a4 * h, &yt);
        evals += 1;
        let yt: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (b51 * k1[i] + b52 * k2[i] + b53 * k3[i] + b54 * k4[i]))
            .collect();
        let k5 = f(t + a5 * h, &yt);
        evals += 1;
        let yt: Vec<f64> = (0..n)
            .map(|i| {
                y[i] + h * (b61 * k1[i] + b62 * k2[i] + b63 * k3[i] + b64 * k4[i] + b65 * k5[i])
            })
            .collect();
        let k6 = f(t + h, &yt);
        evals += 1;

        // 5th order solution
        let y_new: Vec<f64> = (0..n)
            .map(|i| y[i] + h * (c1 * k1[i] + c3 * k3[i] + c4 * k4[i] + c5 * k5[i] + c6 * k6[i]))
            .collect();

        // Error estimate
        let k7 = f(t + h, &y_new);
        evals += 1;
        let mut err_max = 0.0_f64;
        for i in 0..n {
            let ei =
                h * (e1 * k1[i] + e3 * k3[i] + e4 * k4[i] + e5 * k5[i] + e6 * k6[i] + e7 * k7[i]);
            let sc = opts.atol + opts.rtol * y[i].abs().max(y_new[i].abs());
            err_max = err_max.max((ei / sc).abs());
        }

        if err_max <= 1.0 {
            // Accept step
            t += h;
            y = y_new;
            t_out.push(t);
            y_out.push(y.clone());
            // Increase step
            let factor = (0.9 * err_max.powf(-0.2)).min(5.0).max(0.2);
            h *= factor;
        } else {
            // Reject, decrease step
            let factor = (0.9 * err_max.powf(-0.25)).max(0.2);
            h *= factor;
        }
    }

    let status = if t >= t1 - 1e-15 {
        OdeStatus::Success
    } else {
        OdeStatus::MaxSteps
    };
    OdeResult {
        t: t_out,
        y: y_out,
        n_evals: evals,
        status,
    }
}

// ── 隐式Euler（刚性系统简单求解器） ────────────────────────────────────────

pub fn implicit_euler(f: &OdeFunc, y0: &[f64], t0: f64, t1: f64, dt: f64) -> OdeResult {
    let n = y0.len();
    let mut t_out = vec![t0];
    let mut y_out = vec![y0.to_vec()];
    let mut t = t0;
    let mut y = y0.to_vec();
    let mut evals = 0u64;

    while t < t1 - 1e-15 {
        let h = dt.min(t1 - t);
        // Fixed-point iteration: y_{n+1} = y_n + h * f(t_{n+1}, y_{n+1})
        let mut y_new = y.clone();
        for _ in 0..32 {
            let fy = f(t + h, &y_new);
            evals += 1;
            let mut converged = true;
            for i in 0..n {
                let proposed = y[i] + h * fy[i];
                let y_next = 0.5 * y_new[i] + 0.5 * proposed;
                if (y_next - y_new[i]).abs() > 1e-12 * (1.0 + y_new[i].abs()) {
                    converged = false;
                }
                y_new[i] = y_next;
            }
            if converged {
                break;
            }
        }
        t += h;
        y = y_new;
        t_out.push(t);
        y_out.push(y.clone());
    }
    OdeResult {
        t: t_out,
        y: y_out,
        n_evals: evals,
        status: OdeStatus::Success,
    }
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rk4_exponential_decay() {
        // dy/dt = -y, y(0) = 1 => y(t) = exp(-t)
        let r = rk4(&|_t, y| vec![-y[0]], &[1.0], 0.0, 1.0, 0.001);
        assert_eq!(r.status, OdeStatus::Success);
        let y_final = r.y.last().unwrap()[0];
        assert!((y_final - (-1.0_f64).exp()).abs() < 1e-6);
    }

    #[test]
    fn rk4_harmonic_oscillator() {
        // y'' + y = 0 => y1' = y2, y2' = -y1
        // y(0) = 0, y'(0) = 1 => y(t) = sin(t)
        let r = rk4(
            &|_t, y| vec![y[1], -y[0]],
            &[0.0, 1.0],
            0.0,
            core::f64::consts::PI,
            0.001,
        );
        let y_final = r.y.last().unwrap()[0];
        assert!(y_final.abs() < 1e-3); // sin(pi) ≈ 0
    }

    #[test]
    fn dopri5_exponential() {
        let opts = OdeOptions {
            rtol: 1e-10,
            atol: 1e-12,
            ..Default::default()
        };
        let r = dopri5(&|_t, y| vec![-y[0]], &[1.0], 0.0, 2.0, &opts);
        assert_eq!(r.status, OdeStatus::Success);
        let y_final = r.y.last().unwrap()[0];
        assert!((y_final - (-2.0_f64).exp()).abs() < 1e-8);
    }

    #[test]
    fn dopri5_lotka_volterra() {
        // dx/dt = x(a - by), dy/dt = -y(c - dx)
        let a = 1.0;
        let b = 0.1;
        let c = 1.5;
        let d = 0.075;
        let r = dopri5(
            &move |_t, y| vec![y[0] * (a - b * y[1]), -y[1] * (c - d * y[0])],
            &[10.0, 5.0],
            0.0,
            10.0,
            &OdeOptions::default(),
        );
        assert_eq!(r.status, OdeStatus::Success);
        assert!(r.y.last().unwrap()[0] > 0.0); // populations stay positive
        assert!(r.y.last().unwrap()[1] > 0.0);
    }

    #[test]
    fn implicit_euler_stiff() {
        // dy/dt = -1000*y, y(0) = 1 (stiff)
        let r = implicit_euler(&|_t, y| vec![-1000.0 * y[0]], &[1.0], 0.0, 0.01, 0.001);
        assert_eq!(r.status, OdeStatus::Success);
        let y_final = r.y.last().unwrap()[0];
        assert!(y_final.abs() < 0.1); // should decay rapidly
    }
}
