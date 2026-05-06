//! 插值与逼近理论 — 专题07
//!
//! Lagrange、Newton、重心、PCHIP、Akima、Chebyshev逼近、最小二乘拟合。

use core::f64::consts::PI;

// ── 节点生成 ────────────────────────────────────────────────────────────────

pub fn nodes_uniform(a: f64, b: f64, n: usize) -> Vec<f64> {
    if n <= 1 {
        return vec![0.5 * (a + b)];
    }
    (0..n)
        .map(|i| a + (b - a) * i as f64 / (n - 1) as f64)
        .collect()
}

pub fn nodes_chebyshev(a: f64, b: f64, n: usize) -> Vec<f64> {
    (0..n)
        .map(|i| {
            let theta = PI * (2 * i + 1) as f64 / (2.0 * n as f64);
            0.5 * (a + b) + 0.5 * (b - a) * theta.cos()
        })
        .collect()
}

pub fn nodes_chebyshev2(a: f64, b: f64, n: usize) -> Vec<f64> {
    let d = if n > 1 { (n - 1) as f64 } else { 1.0 };
    (0..n)
        .map(|i| 0.5 * (a + b) + 0.5 * (b - a) * (PI * i as f64 / d).cos())
        .collect()
}

// ── Lagrange 插值 ───────────────────────────────────────────────────────────

pub fn lagrange(x: &[f64], y: &[f64], t: f64) -> f64 {
    let n = x.len();
    let mut result = 0.0;
    for i in 0..n {
        let mut li = 1.0;
        for j in 0..n {
            if i != j {
                li *= (t - x[j]) / (x[i] - x[j]);
            }
        }
        result += y[i] * li;
    }
    result
}

// ── Newton 差商插值 ─────────────────────────────────────────────────────────

pub fn newton_dd(x: &[f64], y: &[f64], t: f64) -> f64 {
    let n = x.len();
    let mut dd = y.to_vec();
    for j in 1..n {
        for i in (j..n).rev() {
            dd[i] = (dd[i] - dd[i - 1]) / (x[i] - x[i - j]);
        }
    }
    let mut result = dd[n - 1];
    for i in (0..n - 1).rev() {
        result = result * (t - x[i]) + dd[i];
    }
    result
}

// ── 重心插值 ────────────────────────────────────────────────────────────────

pub fn barycentric_weights(x: &[f64]) -> Vec<f64> {
    let n = x.len();
    let mut w = vec![1.0; n];
    for i in 0..n {
        for j in 0..n {
            if i != j {
                w[i] *= x[i] - x[j];
            }
        }
        w[i] = 1.0 / w[i];
    }
    w
}

pub fn barycentric(x: &[f64], y: &[f64], w: &[f64], t: f64) -> f64 {
    let mut num = 0.0;
    let mut den = 0.0;
    for i in 0..x.len() {
        let d = t - x[i];
        if d.abs() < 1e-300 {
            return y[i];
        }
        let q = w[i] / d;
        num += q * y[i];
        den += q;
    }
    num / den
}

pub fn neville(x: &[f64], y: &[f64], t: f64) -> f64 {
    let n = x.len();
    let mut p = y.to_vec();
    for j in 1..n {
        for i in (j..n).rev() {
            p[i] = ((t - x[i - j]) * p[i] - (t - x[i]) * p[i - 1]) / (x[i] - x[i - j]);
        }
    }
    p[n - 1]
}

// ── PCHIP ───────────────────────────────────────────────────────────────────

pub fn pchip_slopes(x: &[f64], y: &[f64]) -> Vec<f64> {
    let n = x.len();
    let m = n - 1;
    let h: Vec<f64> = (0..m).map(|i| x[i + 1] - x[i]).collect();
    let delta: Vec<f64> = (0..m).map(|i| (y[i + 1] - y[i]) / h[i]).collect();
    let mut s = vec![0.0; n];
    s[0] = delta[0];
    s[m] = delta[m - 1];
    for i in 1..m {
        if delta[i - 1] * delta[i] <= 0.0 {
            s[i] = 0.0;
        } else {
            let w1 = 2.0 * h[i] + h[i - 1];
            let w2 = h[i] + 2.0 * h[i - 1];
            s[i] = (w1 + w2) / (w1 / delta[i - 1] + w2 / delta[i]);
        }
    }
    s
}

pub fn hermite_eval(x: &[f64], y: &[f64], slopes: &[f64], t: f64) -> f64 {
    let n = x.len();
    let mut i = 0;
    for j in 0..n - 1 {
        if t >= x[j] && t <= x[j + 1] {
            i = j;
            break;
        }
    }
    if t < x[0] {
        i = 0;
    }
    if t > x[n - 1] {
        i = n - 2;
    }
    let h = x[i + 1] - x[i];
    let s = (t - x[i]) / h;
    let h00 = (1.0 + 2.0 * s) * (1.0 - s) * (1.0 - s);
    let h10 = s * (1.0 - s) * (1.0 - s);
    let h01 = s * s * (3.0 - 2.0 * s);
    let h11 = s * s * (s - 1.0);
    h00 * y[i] + h10 * h * slopes[i] + h01 * y[i + 1] + h11 * h * slopes[i + 1]
}

// ── Akima ───────────────────────────────────────────────────────────────────

pub fn akima_slopes(x: &[f64], y: &[f64]) -> Vec<f64> {
    let n = x.len();
    let m = n - 1;
    let mut d = vec![0.0; m + 4];
    for i in 0..m {
        d[i + 2] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
    }
    d[1] = 2.0 * d[2] - d[3];
    d[0] = 2.0 * d[1] - d[2];
    d[m + 2] = 2.0 * d[m + 1] - d[m];
    d[m + 3] = 2.0 * d[m + 2] - d[m + 1];

    let mut s = vec![0.0; n];
    for i in 0..n {
        let w1 = (d[i + 3] - d[i + 2]).abs();
        let w2 = (d[i + 1] - d[i]).abs();
        if w1 + w2 < 1e-300 {
            s[i] = 0.5 * (d[i + 1] + d[i + 2]);
        } else {
            s[i] = (w1 * d[i + 1] + w2 * d[i + 2]) / (w1 + w2);
        }
    }
    s
}

// ── 多项式拟合（最小二乘） ──────────────────────────────────────────────────

pub fn polyfit(x: &[f64], y: &[f64], degree: usize) -> Vec<f64> {
    let m = degree + 1;
    let n = x.len();
    let mut ata = vec![0.0; m * m];
    let mut aty = vec![0.0; m];
    for k in 0..n {
        let mut xi = 1.0;
        for i in 0..m {
            aty[i] += xi * y[k];
            let mut xj = 1.0;
            for j in 0..m {
                ata[i * m + j] += xi * xj;
                xj *= x[k];
            }
            xi *= x[k];
        }
    }
    // Gaussian elimination
    let mut aug = vec![0.0; m * (m + 1)];
    for i in 0..m {
        for j in 0..m {
            aug[i * (m + 1) + j] = ata[i * m + j];
        }
        aug[i * (m + 1) + m] = aty[i];
    }
    for col in 0..m {
        let mut pivot = col;
        for row in col + 1..m {
            if aug[row * (m + 1) + col].abs() > aug[pivot * (m + 1) + col].abs() {
                pivot = row;
            }
        }
        if pivot != col {
            for j in 0..=m {
                aug.swap(col * (m + 1) + j, pivot * (m + 1) + j);
            }
        }
        let diag = aug[col * (m + 1) + col];
        if diag.abs() < 1e-300 {
            return vec![0.0; m];
        }
        for row in col + 1..m {
            let factor = aug[row * (m + 1) + col] / diag;
            for j in col..=m {
                aug[row * (m + 1) + j] -= factor * aug[col * (m + 1) + j];
            }
        }
    }
    let mut coeffs = vec![0.0; m];
    for i in (0..m).rev() {
        coeffs[i] = aug[i * (m + 1) + m];
        for j in i + 1..m {
            coeffs[i] -= aug[i * (m + 1) + j] * coeffs[j];
        }
        coeffs[i] /= aug[i * (m + 1) + i];
    }
    coeffs
}

pub fn polyeval(coeffs: &[f64], t: f64) -> f64 {
    let mut r = *coeffs.last().unwrap_or(&0.0);
    for i in (0..coeffs.len().saturating_sub(1)).rev() {
        r = r * t + coeffs[i];
    }
    r
}

// ── Chebyshev 逼近 ──────────────────────────────────────────────────────────

pub fn cheb_approx(f: impl Fn(f64) -> f64, a: f64, b: f64, n: usize) -> Vec<f64> {
    let fvals: Vec<f64> = (0..n)
        .map(|k| {
            let theta = PI * (k as f64 + 0.5) / n as f64;
            let xk = 0.5 * (a + b) + 0.5 * (b - a) * theta.cos();
            f(xk)
        })
        .collect();
    let mut coeffs: Vec<f64> = (0..n)
        .map(|j| {
            let sum: f64 = (0..n)
                .map(|k| {
                    let theta = PI * (k as f64 + 0.5) / n as f64;
                    fvals[k] * (j as f64 * theta).cos()
                })
                .sum();
            2.0 * sum / n as f64
        })
        .collect();
    coeffs[0] *= 0.5;
    coeffs
}

pub fn cheb_eval(coeffs: &[f64], a: f64, b: f64, t: f64) -> f64 {
    let u = (2.0 * t - a - b) / (b - a);
    let n = coeffs.len();
    let (mut b1, mut b2) = (0.0, 0.0);
    for j in (1..n).rev() {
        let tmp = 2.0 * u * b1 - b2 + coeffs[j];
        b2 = b1;
        b1 = tmp;
    }
    u * b1 - b2 + coeffs[0]
}

// ── Lebesgue 常数 ───────────────────────────────────────────────────────────

pub fn lebesgue_constant(x: &[f64], n_test: usize) -> f64 {
    let n = x.len();
    let a = x[0];
    let b = x[n - 1];
    let mut max_lambda = 0.0_f64;
    for k in 0..n_test {
        let t = a + (b - a) * k as f64 / (n_test - 1).max(1) as f64;
        let lambda: f64 = (0..n)
            .map(|i| {
                let mut li = 1.0;
                for j in 0..n {
                    if i != j {
                        li *= (t - x[j]) / (x[i] - x[j]);
                    }
                }
                li.abs()
            })
            .sum();
        if lambda > max_lambda {
            max_lambda = lambda;
        }
    }
    max_lambda
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lagrange_exact_poly() {
        let x = vec![0.0, 1.0, 2.0];
        let y = vec![0.0, 1.0, 4.0]; // y = x^2
        assert!((lagrange(&x, &y, 1.5) - 2.25).abs() < 1e-12);
    }

    #[test]
    fn newton_dd_matches_lagrange() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![1.0, 2.0, 5.0, 10.0];
        let t = 1.5;
        assert!((newton_dd(&x, &y, t) - lagrange(&x, &y, t)).abs() < 1e-12);
    }

    #[test]
    fn barycentric_matches_lagrange() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![1.0, 0.0, 1.0, 0.0];
        let w = barycentric_weights(&x);
        let t = 1.7;
        assert!((barycentric(&x, &y, &w, t) - lagrange(&x, &y, t)).abs() < 1e-12);
    }

    #[test]
    fn neville_matches_lagrange() {
        let x = vec![0.0, 1.0, 2.0];
        let y = vec![1.0, 3.0, 2.0];
        let t = 0.5;
        assert!((neville(&x, &y, t) - lagrange(&x, &y, t)).abs() < 1e-12);
    }

    #[test]
    fn pchip_monotone() {
        let x = vec![0.0, 1.0, 2.0, 3.0, 4.0];
        let y = vec![0.0, 1.0, 2.0, 3.0, 4.0]; // linear
        let s = pchip_slopes(&x, &y);
        let v = hermite_eval(&x, &y, &s, 2.5);
        assert!((v - 2.5).abs() < 1e-10);
    }

    #[test]
    fn polyfit_linear() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![1.0, 3.0, 5.0, 7.0]; // y = 2x + 1
        let c = polyfit(&x, &y, 1);
        assert!((c[0] - 1.0).abs() < 1e-10);
        assert!((c[1] - 2.0).abs() < 1e-10);
    }

    #[test]
    fn cheb_approx_sin() {
        let c = cheb_approx(|x| x.sin(), 0.0, PI, 10);
        let v = cheb_eval(&c, 0.0, PI, PI / 4.0);
        assert!((v - (PI / 4.0).sin()).abs() < 1e-6);
    }

    #[test]
    fn chebyshev_nodes_better_lebesgue() {
        let n = 10;
        let uniform = nodes_uniform(-1.0, 1.0, n);
        let cheb = nodes_chebyshev(-1.0, 1.0, n);
        let leb_u = lebesgue_constant(&uniform, 200);
        let leb_c = lebesgue_constant(&cheb, 200);
        assert!(leb_c < leb_u); // Chebyshev should have smaller Lebesgue constant
    }

    #[test]
    fn nodes_chebyshev_in_range() {
        let nodes = nodes_chebyshev(-1.0, 1.0, 5);
        for &x in &nodes {
            assert!(x >= -1.0 && x <= 1.0);
        }
    }
}
