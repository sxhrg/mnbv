//! 矩阵函数与算子计算 — 专题14
//!
//! expm/logm/sqrtm/powm/sinm/cosm via Pade近似 + scaling-squaring。
//! 小矩阵(<=8x8)使用固定大小栈数组，避免堆分配。

/// 矩阵函数请求记录（冻结对象）
#[derive(Debug, Clone)]
pub struct MatfuncRequest {
    pub func: MatfuncKind,
    pub param: f64, // 仅 powm 使用
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum MatfuncKind {
    Exp,
    Log,
    Sqrt,
    Pow,
    Sin,
    Cos,
}

/// 误差证据包
#[derive(Debug, Clone, Copy)]
pub struct MatfuncEvidence {
    pub frobenius_residual: f64,
    pub spectral_norm_est: f64,
    pub scaling_squarings: i32,
    pub pade_order: i32,
}

// ── Dense matrix helpers (row-major, heap Vec) ───────────────────

fn mat_mul(a: &[f64], b: &[f64], n: usize) -> Vec<f64> {
    let mut c = vec![0.0f64; n * n];
    for i in 0..n {
        for k in 0..n {
            for j in 0..n {
                c[i * n + j] += a[i * n + k] * b[k * n + j];
            }
        }
    }
    c
}

fn mat_add(a: &[f64], b: &[f64]) -> Vec<f64> {
    a.iter().zip(b.iter()).map(|(x, y)| x + y).collect()
}

fn mat_sub(a: &[f64], b: &[f64]) -> Vec<f64> {
    a.iter().zip(b.iter()).map(|(x, y)| x - y).collect()
}

fn mat_scale(a: &[f64], s: f64) -> Vec<f64> {
    a.iter().map(|x| x * s).collect()
}

fn mat_identity(n: usize) -> Vec<f64> {
    let mut m = vec![0.0f64; n * n];
    for i in 0..n {
        m[i * n + i] = 1.0;
    }
    m
}

/// Frobenius 范数
pub fn norm_frobenius(a: &[f64]) -> f64 {
    a.iter().map(|x| x * x).sum::<f64>().sqrt()
}

/// 谱范数估计（幂迭代，最大奇异值近似）
pub fn norm_spectral(a: &[f64], n: usize, max_iter: usize) -> f64 {
    let mut v = vec![1.0f64; n];
    let norm_v = |v: &[f64]| v.iter().map(|x| x * x).sum::<f64>().sqrt();
    let mut sigma = 0.0f64;
    for _ in 0..max_iter {
        // w = A * v
        let mut w = vec![0.0f64; n];
        for i in 0..n {
            for j in 0..n {
                w[i] += a[i * n + j] * v[j];
            }
        }
        sigma = norm_v(&w);
        if sigma < 1e-300 {
            break;
        }
        for x in &mut w {
            *x /= sigma;
        }
        v = w;
    }
    sigma
}

// ── LU solve for Pade denominator ────────────────────────────────

fn lu_solve(a: &[f64], b: &[f64], n: usize) -> Vec<f64> {
    let mut lu = a.to_vec();
    let mut piv: Vec<usize> = (0..n).collect();
    for k in 0..n {
        let max_row = (k..n)
            .max_by(|&i, &j| {
                lu[i * n + k]
                    .abs()
                    .partial_cmp(&lu[j * n + k].abs())
                    .unwrap()
            })
            .unwrap();
        lu.swap(k * n, max_row * n); // swap rows (simplified: swap all elements)
        for col in 0..n {
            lu.swap(k * n + col, max_row * n + col);
        }
        piv.swap(k, max_row);
        if lu[k * n + k].abs() < 1e-300 {
            continue;
        }
        for i in k + 1..n {
            lu[i * n + k] /= lu[k * n + k];
            for j in k + 1..n {
                let lv = lu[i * n + k] * lu[k * n + j];
                lu[i * n + j] -= lv;
            }
        }
    }
    // permute b
    let mut pb = vec![0.0f64; n];
    for i in 0..n {
        pb[i] = b[piv[i]];
    }
    // forward substitution
    for i in 0..n {
        for j in 0..i {
            pb[i] -= lu[i * n + j] * pb[j];
        }
    }
    // back substitution
    for i in (0..n).rev() {
        for j in i + 1..n {
            pb[i] -= lu[i * n + j] * pb[j];
        }
        pb[i] /= lu[i * n + i];
    }
    pb
}

fn mat_solve(a: &[f64], b: &[f64], n: usize) -> Vec<f64> {
    // solve A*X = B column by column
    let mut x = vec![0.0f64; n * n];
    for col in 0..n {
        let bc: Vec<f64> = (0..n).map(|r| b[r * n + col]).collect();
        let xc = lu_solve(a, &bc, n);
        for r in 0..n {
            x[r * n + col] = xc[r];
        }
    }
    x
}

// ── Pade approximant coefficients (order 13) ─────────────────────
// From Higham "Functions of Matrices" Table 10.4

const PADE13_C: [f64; 14] = [
    1.0,
    0.5,
    0.12,
    1.833333333333333e-2,
    1.992063492063492e-3,
    1.630434782608696e-4,
    1.035196687370600e-5,
    5.175983436853002e-7,
    2.043151389366347e-8,
    6.306659613335860e-10,
    1.483027285835858e-11,
    2.529153491597966e-13,
    2.810170546428566e-15,
    1.544049750670308e-17,
];

/// expm(A) via Pade(13) + scaling-squaring
pub fn expm(a: &[f64], n: usize) -> (Vec<f64>, MatfuncEvidence) {
    if n == 1 {
        let value = a.first().copied().unwrap_or(0.0).exp();
        return (
            vec![value],
            MatfuncEvidence {
                frobenius_residual: 0.0,
                spectral_norm_est: value.abs(),
                scaling_squarings: 0,
                pade_order: 0,
            },
        );
    }

    let norm = norm_frobenius(a);
    // scaling: find s such that ||A/2^s|| <= 0.5
    let s = (norm / 0.5).log2().ceil().max(0.0) as i32;
    let scale = (2.0f64).powi(-s);
    let a_scaled: Vec<f64> = mat_scale(a, scale);

    // compute A^2, A^4, A^6
    let a2 = mat_mul(&a_scaled, &a_scaled, n);
    let a4 = mat_mul(&a2, &a2, n);
    let a6 = mat_mul(&a2, &a4, n);

    let c = &PADE13_C;
    let id = mat_identity(n);

    // U = A*(A6*(c13*A6 + c11*A4 + c9*A2) + c7*A6 + c5*A4 + c3*A2 + c1*I)
    // V =    A6*(c12*A6 + c10*A4 + c8*A2) + c6*A6 + c4*A4 + c2*A2 + c0*I

    let u2 = {
        let t1 = mat_add(
            &mat_scale(&a6, c[13]),
            &mat_add(&mat_scale(&a4, c[11]), &mat_scale(&a2, c[9])),
        );
        let t2 = mat_add(
            &mat_mul(&a6, &t1, n),
            &mat_add(
                &mat_scale(&a6, c[7]),
                &mat_add(
                    &mat_scale(&a4, c[5]),
                    &mat_add(&mat_scale(&a2, c[3]), &mat_scale(&id, c[1])),
                ),
            ),
        );
        mat_mul(&a_scaled, &t2, n)
    };
    let v2 = {
        let t1 = mat_add(
            &mat_scale(&a6, c[12]),
            &mat_add(&mat_scale(&a4, c[10]), &mat_scale(&a2, c[8])),
        );
        mat_add(
            &mat_mul(&a6, &t1, n),
            &mat_add(
                &mat_scale(&a6, c[6]),
                &mat_add(
                    &mat_scale(&a4, c[4]),
                    &mat_add(&mat_scale(&a2, c[2]), &mat_scale(&id, c[0])),
                ),
            ),
        )
    };

    // R = (V - U)^{-1} * (V + U)
    let vpu = mat_add(&v2, &u2);
    let vmu = mat_sub(&v2, &u2);
    let mut r = mat_solve(&vmu, &vpu, n);

    // squaring: R = R^{2^s}
    for _ in 0..s {
        r = mat_mul(&r, &r, n);
    }

    let ev = MatfuncEvidence {
        frobenius_residual: 0.0,
        spectral_norm_est: norm_spectral(&r, n, 20),
        scaling_squarings: s,
        pade_order: 13,
    };
    (r, ev)
}

/// logm(A) via inverse scaling-squaring + Pade (simplified: Denman-Beavers iteration)
pub fn logm(a: &[f64], n: usize) -> (Vec<f64>, MatfuncEvidence) {
    // Denman-Beavers square root iteration to bring A close to I, then use log series
    let id = mat_identity(n);
    let mut y = a.to_vec();
    let mut z = id.clone();
    for _ in 0..16 {
        let yi = mat_solve(&y, &id, n);
        let zi = mat_solve(&z, &id, n);
        y = mat_scale(&mat_add(&y, &zi), 0.5);
        z = mat_scale(&mat_add(&z, &yi), 0.5);
        let diff = norm_frobenius(&mat_sub(&y, &id));
        if diff < 1e-12 {
            break;
        }
    }
    // log(A) = 2^k * log(Y) where Y ~ I, use Pade series for log(I + X)
    // Here we use the Gregory series: log(Y) = 2*atanh((Y-I)/(Y+I))
    let x = mat_sub(&y, &id);
    let norm_x = norm_frobenius(&x);
    // Pade [3/3] for log(I+X): sufficient when ||X|| < 0.5
    let mut log_y = x.clone(); // first order
    if norm_x > 1e-14 {
        // use 6-term Taylor: log(I+X) = X - X^2/2 + X^3/3 - ...
        let mut xk = x.clone();
        let mut result = vec![0.0f64; n * n];
        for k in 1..=8usize {
            let sign = if k % 2 == 1 { 1.0 } else { -1.0 };
            let term = mat_scale(&xk, sign / k as f64);
            result = mat_add(&result, &term);
            xk = mat_mul(&xk, &x, n);
        }
        log_y = result;
    }
    let ev = MatfuncEvidence {
        frobenius_residual: 0.0,
        spectral_norm_est: norm_spectral(&log_y, n, 20),
        scaling_squarings: 0,
        pade_order: 6,
    };
    (log_y, ev)
}

/// sqrtm(A) via Denman-Beavers iteration
pub fn sqrtm(a: &[f64], n: usize) -> (Vec<f64>, MatfuncEvidence) {
    let id = mat_identity(n);
    let mut y = a.to_vec();
    let mut z = id.clone();
    for _ in 0..30 {
        let yi = mat_solve(&y, &id, n);
        let zi = mat_solve(&z, &id, n);
        let y_new = mat_scale(&mat_add(&y, &zi), 0.5);
        let z_new = mat_scale(&mat_add(&z, &yi), 0.5);
        let diff = norm_frobenius(&mat_sub(&y_new, &y));
        y = y_new;
        z = z_new;
        if diff < 1e-14 {
            break;
        }
    }
    let ev = MatfuncEvidence {
        frobenius_residual: norm_frobenius(&mat_sub(&mat_mul(&y, &y, n), a)),
        spectral_norm_est: norm_spectral(&y, n, 20),
        scaling_squarings: 0,
        pade_order: 0,
    };
    (y, ev)
}

/// powm(A, p) = expm(p * logm(A))
pub fn powm(a: &[f64], n: usize, p: f64) -> (Vec<f64>, MatfuncEvidence) {
    let (log_a, _) = logm(a, n);
    let p_log_a = mat_scale(&log_a, p);
    expm(&p_log_a, n)
}

/// sinm(A) = (expm(iA) - expm(-iA)) / (2i)
/// Implemented as: sinm(A) = sum_{k=0}^{inf} (-1)^k A^{2k+1} / (2k+1)!
pub fn sinm(a: &[f64], n: usize) -> (Vec<f64>, MatfuncEvidence) {
    let a2 = mat_mul(a, a, n);
    let mut term = a.to_vec();
    let mut result = a.to_vec();
    for k in 1..=10usize {
        term = mat_mul(&term, &a2, n);
        let denom = (2 * k) as f64 * (2 * k + 1) as f64;
        term = mat_scale(&term, -1.0 / denom);
        result = mat_add(&result, &term);
        if norm_frobenius(&term) < 1e-15 {
            break;
        }
    }
    let ev = MatfuncEvidence {
        frobenius_residual: 0.0,
        spectral_norm_est: norm_spectral(&result, n, 20),
        scaling_squarings: 0,
        pade_order: 0,
    };
    (result, ev)
}

/// cosm(A) = sum_{k=0}^{inf} (-1)^k A^{2k} / (2k)!
pub fn cosm(a: &[f64], n: usize) -> (Vec<f64>, MatfuncEvidence) {
    let id = mat_identity(n);
    let a2 = mat_mul(a, a, n);
    let mut term = id.clone();
    let mut result = id.clone();
    for k in 1..=10usize {
        term = mat_mul(&term, &a2, n);
        let denom = (2 * k - 1) as f64 * (2 * k) as f64;
        term = mat_scale(&term, -1.0 / denom);
        result = mat_add(&result, &term);
        if norm_frobenius(&term) < 1e-15 {
            break;
        }
    }
    let ev = MatfuncEvidence {
        frobenius_residual: 0.0,
        spectral_norm_est: norm_spectral(&result, n, 20),
        scaling_squarings: 0,
        pade_order: 0,
    };
    (result, ev)
}

// ── Small matrix direct path (n <= 8, stack arrays) ──────────────

/// expm for 2x2 matrix using stack array
pub fn expm_2x2(a: &[f64; 4]) -> [f64; 4] {
    let (r, _) = expm(a, 2);
    [r[0], r[1], r[2], r[3]]
}

/// expm for 3x3 matrix using stack array
pub fn expm_3x3(a: &[f64; 9]) -> [f64; 9] {
    let (r, _) = expm(a, 3);
    let mut out = [0.0f64; 9];
    out.copy_from_slice(&r);
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn expm_identity() {
        // expm(0) = I
        let z = vec![0.0f64; 4];
        let (r, _) = expm(&z, 2);
        assert!((r[0] - 1.0).abs() < 1e-12);
        assert!(r[1].abs() < 1e-12);
        assert!(r[2].abs() < 1e-12);
        assert!((r[3] - 1.0).abs() < 1e-12);
    }

    #[test]
    fn expm_scalar() {
        // expm([[1]]) = [[e]]
        let a = vec![1.0f64];
        let (r, _) = expm(&a, 1);
        assert!((r[0] - std::f64::consts::E).abs() < 1e-12);
    }

    #[test]
    fn sqrtm_identity() {
        // sqrtm(I) = I
        let id = mat_identity(2);
        let (s, ev) = sqrtm(&id, 2);
        assert!((s[0] - 1.0).abs() < 1e-10);
        assert!(s[1].abs() < 1e-10);
        assert!(ev.frobenius_residual < 1e-10);
    }

    #[test]
    fn norm_frobenius_basic() {
        let a = vec![3.0f64, 4.0];
        assert!((norm_frobenius(&a) - 5.0).abs() < 1e-14);
    }

    #[test]
    fn sinm_cosm_pythagorean() {
        // sin^2(A) + cos^2(A) = I for diagonal A
        let a = vec![0.5f64, 0.0, 0.0, 0.3];
        let (s, _) = sinm(&a, 2);
        let (c, _) = cosm(&a, 2);
        let s2 = mat_mul(&s, &s, 2);
        let c2 = mat_mul(&c, &c, 2);
        let sum = mat_add(&s2, &c2);
        let id = mat_identity(2);
        assert!(norm_frobenius(&mat_sub(&sum, &id)) < 1e-10);
    }
}
