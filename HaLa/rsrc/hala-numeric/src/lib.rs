//! HaLa Numeric — PDE solvers, interpolation, quadrature, differentiation,
//! floating-point model and utilities.

mod dense_vector;

pub mod anomaly;
pub mod autoselect;
pub mod blas1;
pub mod complex;
pub mod constants;
pub mod diff;
pub mod error_propagation;
pub mod errorviz;
pub mod fallback;
pub mod float_model;
pub mod float_utils;
pub mod formatbridge;
pub mod interp;
pub mod interval;
pub mod matfunc;
pub mod multiprecision;
pub mod ode;
pub mod paramsweep;
pub mod quadrature;
pub mod quality;
pub mod random;
pub mod reduction;
pub mod rootfind;
pub mod series;
pub mod special;
pub mod spline;
pub mod tutorial;
pub mod units;
pub mod winsimd;

pub use blas1::{
    dense_vector_axpy, dense_vector_copy, dense_vector_fill, dense_vector_scal, dense_vector_vadd,
    dense_vector_vmul,
};
pub use dense_vector::DenseVectorError;
pub use reduction::{dense_vector_asum, dense_vector_dot, dense_vector_nrm2, dense_vector_sum};

use std::f64::consts::PI;

// ── Interpolation ──

pub fn interp1d(x: &[f64], y: &[f64], x_new: &[f64]) -> Vec<f64> {
    x_new
        .iter()
        .map(|&xn| {
            if xn <= x[0] {
                return y[0];
            }
            if xn >= *x.last().unwrap() {
                return *y.last().unwrap();
            }
            let idx = x.partition_point(|&v| v < xn).saturating_sub(1);
            let t = (xn - x[idx]) / (x[idx + 1] - x[idx]);
            y[idx] + t * (y[idx + 1] - y[idx])
        })
        .collect()
}

pub fn lagrange_interp(x: &[f64], y: &[f64], x_eval: f64) -> f64 {
    let n = x.len();
    let mut result = 0.0;
    for i in 0..n {
        let mut li = 1.0;
        for j in 0..n {
            if i != j {
                li *= (x_eval - x[j]) / (x[i] - x[j]);
            }
        }
        result += y[i] * li;
    }
    result
}

pub struct CubicSpline {
    x: Vec<f64>,
    a: Vec<f64>,
    b: Vec<f64>,
    c: Vec<f64>,
    d: Vec<f64>,
}
impl CubicSpline {
    pub fn new(x: &[f64], y: &[f64]) -> Self {
        let n = x.len() - 1;
        let a = y.to_vec();
        let mut h = vec![0.0; n];
        for i in 0..n {
            h[i] = x[i + 1] - x[i];
        }
        let mut alpha = vec![0.0; n + 1];
        for i in 1..n {
            alpha[i] = 3.0 / h[i] * (a[i + 1] - a[i]) - 3.0 / h[i - 1] * (a[i] - a[i - 1]);
        }
        let mut c = vec![0.0; n + 1];
        let mut l = vec![1.0; n + 1];
        let mut mu = vec![0.0; n + 1];
        let mut z = vec![0.0; n + 1];
        for i in 1..n {
            l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
            mu[i] = h[i] / l[i];
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
        }
        let mut b = vec![0.0; n];
        let mut d = vec![0.0; n];
        for j in (0..n).rev() {
            c[j] = z[j] - mu[j] * c[j + 1];
            b[j] = (a[j + 1] - a[j]) / h[j] - h[j] * (c[j + 1] + 2.0 * c[j]) / 3.0;
            d[j] = (c[j + 1] - c[j]) / (3.0 * h[j]);
        }
        CubicSpline {
            x: x.to_vec(),
            a,
            b,
            c: c[..n].to_vec(),
            d,
        }
    }
    pub fn eval(&self, xv: f64) -> f64 {
        let n = self.x.len() - 1;
        let i = self.x[..n]
            .partition_point(|&v| v <= xv)
            .saturating_sub(1)
            .min(n - 1);
        let dx = xv - self.x[i];
        self.a[i] + self.b[i] * dx + self.c[i] * dx * dx + self.d[i] * dx * dx * dx
    }
}

// ── Quadrature ──

pub fn trapz(y: &[f64], dx: f64) -> f64 {
    if y.len() < 2 {
        return 0.0;
    }
    let mut s = 0.0;
    for i in 0..y.len() - 1 {
        s += (y[i] + y[i + 1]) * dx / 2.0;
    }
    s
}

pub fn simps(y: &[f64], dx: f64) -> f64 {
    let n = y.len();
    if n < 3 {
        return trapz(y, dx);
    }
    let mut s = y[0] + y[n - 1];
    for i in 1..n - 1 {
        s += if i % 2 == 0 { 2.0 * y[i] } else { 4.0 * y[i] };
    }
    s * dx / 3.0
}

pub fn gauss_legendre<F: Fn(f64) -> f64>(f: F, a: f64, b: f64, n: usize) -> f64 {
    // 5-point Gauss-Legendre nodes and weights
    let nodes = [
        -0.9061798459,
        -0.5384693101,
        0.0,
        0.5384693101,
        0.9061798459,
    ];
    let weights = [
        0.2369268851,
        0.4786286705,
        0.5688888889,
        0.4786286705,
        0.2369268851,
    ];
    let h = (b - a) / n as f64;
    let mut total = 0.0;
    for i in 0..n {
        let ai = a + i as f64 * h;
        let bi = ai + h;
        let mid = (ai + bi) / 2.0;
        let half = (bi - ai) / 2.0;
        for j in 0..5 {
            total += weights[j] * f(mid + half * nodes[j]) * half;
        }
    }
    total
}

// ── Differentiation ──

pub fn diff_forward(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x + h) - f(x)) / h
}
pub fn diff_central(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    (f(x + h) - f(x - h)) / (2.0 * h)
}
pub fn diff_richardson(f: &dyn Fn(f64) -> f64, x: f64, h: f64) -> f64 {
    let d1 = diff_central(f, x, h);
    let d2 = diff_central(f, x, h / 2.0);
    (4.0 * d2 - d1) / 3.0
}

pub fn gradient(f: &dyn Fn(&[f64]) -> f64, x: &[f64], h: f64) -> Vec<f64> {
    let n = x.len();
    let mut g = vec![0.0; n];
    let mut xp = x.to_vec();
    for i in 0..n {
        xp[i] = x[i] + h;
        let fp = f(&xp);
        xp[i] = x[i] - h;
        let fm = f(&xp);
        g[i] = (fp - fm) / (2.0 * h);
        xp[i] = x[i];
    }
    g
}

pub fn hessian(f: &dyn Fn(&[f64]) -> f64, x: &[f64], h: f64) -> Vec<Vec<f64>> {
    let n = x.len();
    let mut hess = vec![vec![0.0; n]; n];
    let mut xp = x.to_vec();
    for i in 0..n {
        for j in 0..=i {
            xp[i] += h;
            xp[j] += h;
            let fpp = f(&xp);
            xp[j] -= 2.0 * h;
            let fpm = f(&xp);
            xp[i] -= 2.0 * h;
            let fmm = f(&xp);
            xp[j] += 2.0 * h;
            let fmp = f(&xp);
            hess[i][j] = (fpp - fpm - fmp + fmm) / (4.0 * h * h);
            hess[j][i] = hess[i][j];
            xp[i] = x[i];
            xp[j] = x[j];
        }
    }
    hess
}

// ── PDE solvers ──

pub fn heat_equation_1d(u0: &[f64], alpha: f64, dx: f64, dt: f64, n_steps: usize) -> Vec<Vec<f64>> {
    let n = u0.len();
    let r = alpha * dt / (dx * dx);
    let mut u = u0.to_vec();
    let mut result = vec![u.clone()];
    for _ in 0..n_steps {
        let mut u_new = u.clone();
        for i in 1..n - 1 {
            u_new[i] = u[i] + r * (u[i + 1] - 2.0 * u[i] + u[i - 1]);
        }
        u = u_new;
        result.push(u.clone());
    }
    result
}

pub fn wave_equation_1d(
    u0: &[f64],
    v0: &[f64],
    c: f64,
    dx: f64,
    dt: f64,
    n_steps: usize,
) -> Vec<Vec<f64>> {
    let n = u0.len();
    let r2 = (c * dt / dx).powi(2);
    let mut u_prev = u0.to_vec();
    let mut u_curr = u0.to_vec();
    // First step using initial velocity
    for i in 1..n - 1 {
        u_curr[i] = u0[i] + v0[i] * dt + 0.5 * r2 * (u0[i + 1] - 2.0 * u0[i] + u0[i - 1]);
    }
    let mut result = vec![u_prev.clone(), u_curr.clone()];
    for _ in 2..=n_steps {
        let mut u_next = vec![0.0; n];
        for i in 1..n - 1 {
            u_next[i] = 2.0 * u_curr[i] - u_prev[i]
                + r2 * (u_curr[i + 1] - 2.0 * u_curr[i] + u_curr[i - 1]);
        }
        u_prev = u_curr;
        u_curr = u_next;
        result.push(u_curr.clone());
    }
    result
}

pub fn laplace_2d(
    nx: usize,
    ny: usize,
    boundary: &[Vec<f64>],
    tol: f64,
    max_iter: usize,
) -> Vec<Vec<f64>> {
    let mut u = boundary.to_vec();
    for _ in 0..max_iter {
        let mut max_diff = 0.0f64;
        for i in 1..nx - 1 {
            for j in 1..ny - 1 {
                let new_val = 0.25 * (u[i + 1][j] + u[i - 1][j] + u[i][j + 1] + u[i][j - 1]);
                max_diff = max_diff.max((new_val - u[i][j]).abs());
                u[i][j] = new_val;
            }
        }
        if max_diff < tol {
            break;
        }
    }
    u
}

// ── FFT ──

pub fn fft(x: &[(f64, f64)]) -> Vec<(f64, f64)> {
    let n = x.len();
    if n <= 1 {
        return x.to_vec();
    }
    let mut re: Vec<f64> = x.iter().map(|c| c.0).collect();
    let mut im: Vec<f64> = x.iter().map(|c| c.1).collect();
    let mut j = 0usize;
    for i in 0..n {
        if i < j {
            re.swap(i, j);
            im.swap(i, j);
        }
        let mut m = n >> 1;
        while m >= 1 && j >= m {
            j -= m;
            m >>= 1;
        }
        j += m;
    }
    let mut len = 2;
    while len <= n {
        let half = len / 2;
        let angle = -2.0 * PI / len as f64;
        let (wn_re, wn_im) = (angle.cos(), angle.sin());
        let mut i = 0;
        while i < n {
            let (mut w_re, mut w_im) = (1.0, 0.0);
            for k in 0..half {
                let (u_re, u_im) = (re[i + k], im[i + k]);
                let v_re = re[i + k + half] * w_re - im[i + k + half] * w_im;
                let v_im = re[i + k + half] * w_im + im[i + k + half] * w_re;
                re[i + k] = u_re + v_re;
                im[i + k] = u_im + v_im;
                re[i + k + half] = u_re - v_re;
                im[i + k + half] = u_im - v_im;
                let nw = w_re * wn_re - w_im * wn_im;
                w_im = w_re * wn_im + w_im * wn_re;
                w_re = nw;
            }
            i += len;
        }
        len <<= 1;
    }
    re.into_iter().zip(im.into_iter()).collect()
}

pub fn ifft(x: &[(f64, f64)]) -> Vec<(f64, f64)> {
    let n = x.len() as f64;
    let conj: Vec<(f64, f64)> = x.iter().map(|&(r, i)| (r, -i)).collect();
    let mut result = fft(&conj);
    for c in &mut result {
        c.0 /= n;
        c.1 = -c.1 / n;
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_interp1d() {
        let x = vec![0.0, 1.0, 2.0];
        let y = vec![0.0, 1.0, 4.0];
        let r = interp1d(&x, &y, &[0.5, 1.5]);
        assert!((r[0] - 0.5).abs() < 1e-10);
        assert!((r[1] - 2.5).abs() < 1e-10);
    }
    #[test]
    fn test_trapz() {
        let y: Vec<f64> = (0..101)
            .map(|i| {
                let x = i as f64 * 0.01;
                x * x
            })
            .collect();
        let result = trapz(&y, 0.01);
        assert!((result - 1.0 / 3.0).abs() < 0.001);
    }
}
