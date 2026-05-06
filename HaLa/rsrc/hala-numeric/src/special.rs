//! 特殊函数族 — 专题05
//!
//! 正交多项式、指数积分、Airy、Zeta、Fresnel、Dawson、Lambert W等。
//! 纯Rust实现，不依赖外部crate。

use core::f64::consts::PI;

// ── Legendre 多项式 ─────────────────────────────────────────────────────────

/// Legendre P_n(x)，三项递推。
pub fn legendre_p(n: i32, x: f64) -> f64 {
    if n < 0 {
        return 0.0;
    }
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return x;
    }
    let (mut p0, mut p1) = (1.0, x);
    for k in 2..=n {
        let p2 = ((2 * k - 1) as f64 * x * p1 - (k - 1) as f64 * p0) / k as f64;
        p0 = p1;
        p1 = p2;
    }
    p1
}

/// Chebyshev T_n(x)，三项递推。
pub fn chebyshev_t(n: i32, x: f64) -> f64 {
    let n = n.unsigned_abs() as i32;
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return x;
    }
    let (mut t0, mut t1) = (1.0, x);
    for _ in 2..=n {
        let t2 = 2.0 * x * t1 - t0;
        t0 = t1;
        t1 = t2;
    }
    t1
}

/// Chebyshev U_n(x)。
pub fn chebyshev_u(n: i32, x: f64) -> f64 {
    if n < 0 {
        return 0.0;
    }
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return 2.0 * x;
    }
    let (mut u0, mut u1) = (1.0, 2.0 * x);
    for _ in 2..=n {
        let u2 = 2.0 * x * u1 - u0;
        u0 = u1;
        u1 = u2;
    }
    u1
}

/// Hermite H_n(x)（物理学家约定）。
pub fn hermite(n: i32, x: f64) -> f64 {
    if n < 0 {
        return 0.0;
    }
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return 2.0 * x;
    }
    let (mut h0, mut h1) = (1.0, 2.0 * x);
    for k in 2..=n {
        let h2 = 2.0 * x * h1 - 2.0 * (k - 1) as f64 * h0;
        h0 = h1;
        h1 = h2;
    }
    h1
}

/// Laguerre L_n(x)。
pub fn laguerre(n: i32, x: f64) -> f64 {
    if n < 0 {
        return 0.0;
    }
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return 1.0 - x;
    }
    let (mut l0, mut l1) = (1.0, 1.0 - x);
    for k in 2..=n {
        let l2 = ((2 * k - 1) as f64 - x) * l1 / k as f64 - (k - 1) as f64 * l0 / k as f64;
        l0 = l1;
        l1 = l2;
    }
    l1
}

/// 关联Laguerre L_n^alpha(x)。
pub fn assoc_laguerre(n: i32, alpha: f64, x: f64) -> f64 {
    if n < 0 {
        return 0.0;
    }
    if n == 0 {
        return 1.0;
    }
    if n == 1 {
        return 1.0 + alpha - x;
    }
    let (mut l0, mut l1) = (1.0, 1.0 + alpha - x);
    for k in 2..=n {
        let kf = k as f64;
        let l2 = ((2.0 * kf - 1.0 + alpha - x) * l1 - (kf - 1.0 + alpha) * l0) / kf;
        l0 = l1;
        l1 = l2;
    }
    l1
}

// ── 指数积分 ────────────────────────────────────────────────────────────────

/// E1(x) 指数积分，x > 0。
pub fn expint_e1(x: f64) -> f64 {
    if x <= 0.0 {
        return if x == 0.0 { f64::INFINITY } else { f64::NAN };
    }

    if x <= 1.0 {
        let euler = 0.5772156649015329;
        let mut sum = -euler - x.ln();
        let mut term = -x;
        for n in 1..=40 {
            sum -= term / n as f64;
            term *= -x / (n + 1) as f64;
            if term.abs() / (n as f64) < 1e-17 {
                break;
            }
        }
        return sum;
    }

    // Continued fraction for x > 1
    let mut c;
    let mut d;
    let mut b = x + 1.0;
    d = 1.0 / b;
    c = b;
    let mut f = d;
    for n in 1..=60 {
        let a = -(n * n) as f64;
        b += 2.0;
        d = 1.0 / (b + a * d);
        c = b + a / c;
        let delta = c * d;
        f *= delta;
        if (delta - 1.0).abs() < 1e-15 {
            break;
        }
    }
    (-x).exp() * f
}

/// Ei(x) 指数积分。
pub fn expint_ei(x: f64) -> f64 {
    if x == 0.0 {
        return f64::NEG_INFINITY;
    }

    if x.abs() <= 40.0 {
        let euler = 0.5772156649015329;
        let mut sum = euler + x.abs().ln();
        let mut term = x;
        for n in 1..=60 {
            sum += term / n as f64;
            term *= x / (n + 1) as f64;
            if (term / n as f64).abs() < 1e-17 * sum.abs() {
                break;
            }
        }
        return sum;
    }

    // Asymptotic
    let mut sum: f64 = 1.0;
    let mut term = 1.0;
    for n in 1..=30 {
        term *= n as f64 / x;
        if term.abs() > sum.abs() {
            break;
        }
        sum += term;
    }
    x.exp() / x * sum
}

/// Si(x) 正弦积分。
pub fn si(x: f64) -> f64 {
    let mut sum = 0.0;
    let mut term = x;
    let x2 = x * x;
    for n in 0..=40 {
        let k = 2 * n + 1;
        sum += term / k as f64;
        term *= -x2 / ((k + 1) * (k + 2)) as f64;
        if (term / k as f64).abs() < 1e-17 * sum.abs() {
            break;
        }
    }
    sum
}

/// Ci(x) 余弦积分，x > 0。
pub fn ci(x: f64) -> f64 {
    if x <= 0.0 {
        return if x == 0.0 {
            f64::NEG_INFINITY
        } else {
            f64::NAN
        };
    }
    let euler = 0.5772156649015329;
    let mut sum = euler + x.ln();
    let x2 = x * x;
    let mut term = -x2 / 4.0;
    for n in 1..=40 {
        let k = 2 * n;
        sum += term / k as f64;
        term *= -x2 / ((k + 1) * (k + 2)) as f64;
        if (term / k as f64).abs() < 1e-17 * sum.abs() {
            break;
        }
    }
    sum
}

// ── Zeta 函数 ───────────────────────────────────────────────────────────────

/// Riemann zeta(s)。
pub fn zeta(s: f64) -> f64 {
    if s == 1.0 {
        return f64::INFINITY;
    }
    if s == 0.0 {
        return -0.5;
    }

    if s > 1.0 {
        let n_terms = 50;
        let mut sum = 0.0;
        for n in 1..n_terms {
            sum += 1.0 / (n as f64).powf(s);
        }
        // Euler-Maclaurin remainder
        let nf = n_terms as f64;
        sum += nf.powf(1.0 - s) / (s - 1.0);
        sum += 0.5 / nf.powf(s);
        sum += s / (12.0 * nf.powf(s) * nf);
        return sum;
    }

    if s > 0.0 {
        // Via alternating series for eta
        let mut eta = 0.0;
        for n in 0..60 {
            let term = 1.0 / ((n + 1) as f64).powf(s);
            eta += if n % 2 == 0 { term } else { -term };
        }
        let factor = 1.0 - 2.0_f64.powf(1.0 - s);
        if factor.abs() < 1e-15 {
            return f64::NAN;
        }
        return eta / factor;
    }

    // Reflection formula for s < 0
    let z1ms = zeta(1.0 - s);
    2.0_f64.powf(s) * PI.powf(s - 1.0) * (PI * s / 2.0).sin() * gamma(1.0 - s) * z1ms
}

// ── Gamma (needed for zeta reflection) ──────────────────────────────────────

/// Gamma function via Lanczos approximation.
pub fn gamma(x: f64) -> f64 {
    if x <= 0.0 {
        let n = (-x) as i32;
        if x == -(n as f64) {
            return f64::INFINITY;
        }
    }
    if x < 0.5 {
        return PI / ((PI * x).sin() * gamma(1.0 - x));
    }
    let c = [
        0.99999999999980993,
        676.5203681218851,
        -1259.1392167224028,
        771.32342877765313,
        -176.61502916214059,
        12.507343278686905,
        -0.13857109526572012,
        9.9843695780195716e-6,
        1.5056327351493116e-7,
    ];
    let x = x - 1.0;
    let t = x + 7.5;
    let mut a = c[0];
    for i in 1..9 {
        a += c[i] / (x + i as f64);
    }
    (2.0 * PI).sqrt() * t.powf(x + 0.5) * (-t).exp() * a
}

// ── Dawson ──────────────────────────────────────────────────────────────────

/// Dawson函数 D(x) = exp(-x^2) * integral_0^x exp(t^2) dt。
pub fn dawson(x: f64) -> f64 {
    if x.abs() < 4.0 {
        let mut sum = 0.0;
        let mut term = x;
        let x2 = x * x;
        for n in 0..=40 {
            sum += term;
            term *= -2.0 * x2 / (2 * n + 3) as f64;
            if term.abs() < 1e-17 * sum.abs() {
                break;
            }
        }
        return sum;
    }
    // Asymptotic
    let mut sum = 0.0;
    let mut term = 1.0;
    let inv2x2 = 1.0 / (2.0 * x * x);
    for n in 0..=20 {
        sum += term;
        term *= (2 * n + 1) as f64 * inv2x2;
        if term.abs() > sum.abs() {
            break;
        }
    }
    sum / (2.0 * x)
}

// ── Lambert W ───────────────────────────────────────────────────────────────

/// Lambert W_0(x)，主支。
pub fn lambert_w0(x: f64) -> f64 {
    let inv_e = 1.0 / core::f64::consts::E;
    if x < -inv_e {
        return f64::NAN;
    }
    if x == 0.0 {
        return 0.0;
    }

    let mut w = if x < 1.0 {
        x * (1.0 - x * (1.0 - 2.0 * x))
    } else {
        let l = x.ln();
        if l > 3.0 {
            l - l.ln()
        } else {
            l
        }
    };

    for _ in 0..20 {
        let ew = w.exp();
        let wew = w * ew;
        let f = wew - x;
        let fp = ew * (w + 1.0);
        if fp.abs() < 1e-300 {
            break;
        }
        let fpp = ew * (w + 2.0);
        let dw = -f / (fp - f * fpp / (2.0 * fp));
        w += dw;
        if dw.abs() < 1e-15 * (1.0 + w.abs()) {
            break;
        }
    }
    w
}

// ── Pochhammer / Binomial ───────────────────────────────────────────────────

/// Pochhammer符号 (a)_n。
pub fn pochhammer(a: f64, n: i32) -> f64 {
    if n <= 0 {
        return 1.0;
    }
    let mut r = 1.0;
    for i in 0..n {
        r *= a + i as f64;
    }
    r
}

/// 二项式系数 C(n,k)。
pub fn binomial(n: i32, k: i32) -> f64 {
    if k < 0 || k > n {
        return 0.0;
    }
    if k == 0 || k == n {
        return 1.0;
    }
    let k = k.min(n - k);
    let mut r = 1.0;
    for i in 0..k {
        r *= (n - i) as f64 / (i + 1) as f64;
    }
    r
}

// ── Hypergeometric ──────────────────────────────────────────────────────────

/// Kummer 1F1(a; b; x)。
pub fn hyp1f1(a: f64, b: f64, x: f64) -> f64 {
    let mut sum = 1.0;
    let mut term = 1.0;
    for n in 1..=200 {
        term *= (a + n as f64 - 1.0) * x / ((b + n as f64 - 1.0) * n as f64);
        sum += term;
        if term.abs() < 1e-16 * sum.abs() {
            break;
        }
    }
    sum
}

/// Gauss 2F1(a, b; c; x)，|x| < 1。
pub fn hyp2f1(a: f64, b: f64, c: f64, x: f64) -> f64 {
    if x.abs() >= 1.0 {
        return f64::NAN;
    }
    let mut sum = 1.0;
    let mut term = 1.0;
    for n in 1..=200 {
        let nf = n as f64;
        term *= (a + nf - 1.0) * (b + nf - 1.0) * x / ((c + nf - 1.0) * nf);
        sum += term;
        if term.abs() < 1e-16 * sum.abs() {
            break;
        }
    }
    sum
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn legendre_p_values() {
        assert!((legendre_p(0, 0.5) - 1.0).abs() < 1e-15);
        assert!((legendre_p(1, 0.5) - 0.5).abs() < 1e-15);
        assert!((legendre_p(2, 0.5) - (-0.125)).abs() < 1e-14);
    }

    #[test]
    fn chebyshev_t_values() {
        assert!((chebyshev_t(0, 0.5) - 1.0).abs() < 1e-15);
        assert!((chebyshev_t(1, 0.5) - 0.5).abs() < 1e-15);
        assert!((chebyshev_t(2, 0.5) - (-0.5)).abs() < 1e-14);
    }

    #[test]
    fn hermite_values() {
        assert!((hermite(0, 1.0) - 1.0).abs() < 1e-15);
        assert!((hermite(1, 1.0) - 2.0).abs() < 1e-15);
        assert!((hermite(2, 1.0) - 2.0).abs() < 1e-14); // H2(x) = 4x^2 - 2
    }

    #[test]
    fn laguerre_values() {
        assert!((laguerre(0, 1.0) - 1.0).abs() < 1e-15);
        assert!((laguerre(1, 1.0) - 0.0).abs() < 1e-15);
        assert!((laguerre(2, 1.0) - (-0.5)).abs() < 1e-14);
    }

    #[test]
    fn expint_e1_basic() {
        // E1(1) ≈ 0.21938393...
        let v = expint_e1(1.0);
        assert!((v - 0.21938393).abs() < 1e-6);
    }

    #[test]
    fn expint_ei_basic() {
        // Ei(1) ≈ 1.89511781...
        let v = expint_ei(1.0);
        assert!((v - 1.89511781).abs() < 1e-5);
    }

    #[test]
    fn zeta_known_values() {
        // zeta(2) = pi^2/6 ≈ 1.6449340668...
        let z2 = zeta(2.0);
        assert!((z2 - PI * PI / 6.0).abs() < 1e-8);

        // zeta(0) = -0.5
        assert!((zeta(0.0) - (-0.5)).abs() < 1e-15);
    }

    #[test]
    fn gamma_basic() {
        // Gamma(1) = 1, Gamma(5) = 24
        assert!((gamma(1.0) - 1.0).abs() < 1e-12);
        assert!((gamma(5.0) - 24.0).abs() < 1e-10);
    }

    #[test]
    fn dawson_basic() {
        // D(1) ≈ 0.53807950...
        let d = dawson(1.0);
        assert!((d - 0.5380795069).abs() < 1e-5);
    }

    #[test]
    fn lambert_w0_basic() {
        // W(0) = 0, W(e) = 1
        assert!((lambert_w0(0.0)).abs() < 1e-15);
        assert!((lambert_w0(core::f64::consts::E) - 1.0).abs() < 1e-12);
    }

    #[test]
    fn binomial_values() {
        assert!((binomial(5, 2) - 10.0).abs() < 1e-12);
        assert!((binomial(10, 3) - 120.0).abs() < 1e-10);
    }

    #[test]
    fn pochhammer_values() {
        // (1)_5 = 5! = 120
        assert!((pochhammer(1.0, 5) - 120.0).abs() < 1e-10);
    }

    #[test]
    fn hyp1f1_exp() {
        // 1F1(1;1;x) = exp(x)
        let v = hyp1f1(1.0, 1.0, 1.0);
        assert!((v - core::f64::consts::E).abs() < 1e-10);
    }

    #[test]
    fn si_basic() {
        // Si(pi) ≈ 1.8519370519...
        let v = si(PI);
        assert!((v - 1.8519370519).abs() < 1e-5);
    }
}
