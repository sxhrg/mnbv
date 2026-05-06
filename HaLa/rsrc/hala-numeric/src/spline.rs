//! 样条与曲线构造 — 专题08
//!
//! 三次样条、B样条、Bezier曲线、曲率诊断。

// ── 边界条件 ────────────────────────────────────────────────────────────────

#[derive(Debug, Clone, Copy)]
pub enum BoundaryCondition {
    Natural,
    Clamped { left: f64, right: f64 },
    NotAKnot,
    Periodic,
}

impl Default for BoundaryCondition {
    fn default() -> Self {
        BoundaryCondition::Natural
    }
}

// ── 三次样条段 ──────────────────────────────────────────────────────────────

#[derive(Debug, Clone, Copy)]
pub struct SplineSegment {
    pub x: f64,
    pub a: f64,
    pub b: f64,
    pub c: f64,
    pub d: f64,
}

// ── 曲率诊断卡 ──────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct CurvatureCard {
    pub max_curvature: f64,
    pub min_curvature: f64,
    pub max_curvature_x: f64,
    pub inflection_count: i32,
    pub total_arc_length: f64,
}

// ── 三次样条 ────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct CubicSpline {
    pub segments: Vec<SplineSegment>,
    pub bc: BoundaryCondition,
}

impl CubicSpline {
    pub fn new(x: &[f64], y: &[f64], bc: BoundaryCondition) -> Self {
        let n = x.len();
        let m = n - 1;
        let h: Vec<f64> = (0..m).map(|i| x[i + 1] - x[i]).collect();
        let mut alpha = vec![0.0; n];
        for i in 1..m {
            alpha[i] = 3.0 / h[i] * (y[i + 1] - y[i]) - 3.0 / h[i - 1] * (y[i] - y[i - 1]);
        }

        let mut c = vec![0.0; n];
        let mut l = vec![1.0; n];
        let mut mu = vec![0.0; n];
        let mut z = vec![0.0; n];

        match bc {
            BoundaryCondition::Natural | BoundaryCondition::NotAKnot => {
                for i in 1..m {
                    l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
                    mu[i] = h[i] / l[i];
                    z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
                }
            }
            BoundaryCondition::Clamped { left, right } => {
                l[0] = 2.0 * h[0];
                mu[0] = 0.5;
                z[0] = (3.0 / h[0] * (y[1] - y[0]) - 3.0 * left) / l[0];
                for i in 1..m {
                    l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
                    mu[i] = h[i] / l[i];
                    z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
                }
                l[m] = h[m - 1] * (2.0 - mu[m - 1]);
                z[m] =
                    (3.0 * right - 3.0 / h[m - 1] * (y[m] - y[m - 1]) - h[m - 1] * z[m - 1]) / l[m];
                c[m] = z[m];
            }
            _ => {
                for i in 1..m {
                    l[i] = 2.0 * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
                    mu[i] = h[i] / l[i];
                    z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
                }
            }
        }

        for j in (0..m).rev() {
            c[j] = z[j] - mu[j] * c[j + 1];
        }

        let segments: Vec<SplineSegment> = (0..m)
            .map(|i| SplineSegment {
                x: x[i],
                a: y[i],
                b: (y[i + 1] - y[i]) / h[i] - h[i] * (c[i + 1] + 2.0 * c[i]) / 3.0,
                c: c[i],
                d: (c[i + 1] - c[i]) / (3.0 * h[i]),
            })
            .collect();

        CubicSpline { segments, bc }
    }

    fn find_seg(&self, t: f64) -> usize {
        let n = self.segments.len();
        if n == 0 {
            return 0;
        }
        if t <= self.segments[0].x {
            return 0;
        }
        if t >= self.segments[n - 1].x {
            return n - 1;
        }
        let mut lo = 0;
        let mut hi = n - 1;
        while lo < hi - 1 {
            let mid = (lo + hi) / 2;
            if t < self.segments[mid].x {
                hi = mid;
            } else {
                lo = mid;
            }
        }
        lo
    }

    pub fn eval(&self, t: f64) -> f64 {
        let i = self.find_seg(t);
        let s = &self.segments[i];
        let dx = t - s.x;
        s.a + dx * (s.b + dx * (s.c + dx * s.d))
    }

    pub fn deriv(&self, t: f64) -> f64 {
        let i = self.find_seg(t);
        let s = &self.segments[i];
        let dx = t - s.x;
        s.b + dx * (2.0 * s.c + 3.0 * dx * s.d)
    }

    pub fn deriv2(&self, t: f64) -> f64 {
        let i = self.find_seg(t);
        let s = &self.segments[i];
        let dx = t - s.x;
        2.0 * s.c + 6.0 * dx * s.d
    }

    pub fn integrate(&self, a: f64, b: f64) -> f64 {
        let mut total = 0.0;
        for (idx, seg) in self.segments.iter().enumerate() {
            let x1 = if idx + 1 < self.segments.len() {
                self.segments[idx + 1].x
            } else {
                b
            };
            let lo = a.max(seg.x);
            let hi = b.min(x1);
            if lo >= hi {
                continue;
            }
            let d0 = lo - seg.x;
            let d1 = hi - seg.x;
            total += seg.a * (d1 - d0)
                + seg.b * 0.5 * (d1 * d1 - d0 * d0)
                + seg.c * (d1.powi(3) - d0.powi(3)) / 3.0
                + seg.d * 0.25 * (d1.powi(4) - d0.powi(4));
        }
        total
    }

    pub fn curvature_card(&self) -> CurvatureCard {
        let n_test = self.segments.len() * 20;
        let x_min = self.segments.first().map(|s| s.x).unwrap_or(0.0);
        let x_max = self.segments.last().map(|s| s.x).unwrap_or(1.0);
        let dx = (x_max - x_min) / n_test as f64;

        let mut card = CurvatureCard {
            max_curvature: f64::NEG_INFINITY,
            min_curvature: f64::INFINITY,
            max_curvature_x: x_min,
            inflection_count: 0,
            total_arc_length: 0.0,
        };
        let mut prev_d2 = 0.0;
        for k in 0..=n_test {
            let t = x_min + k as f64 * dx;
            let d1 = self.deriv(t);
            let d2 = self.deriv2(t);
            let denom = (1.0 + d1 * d1).powf(1.5);
            let kappa = d2.abs() / denom;
            if kappa > card.max_curvature {
                card.max_curvature = kappa;
                card.max_curvature_x = t;
            }
            if kappa < card.min_curvature {
                card.min_curvature = kappa;
            }
            if k > 0 {
                if prev_d2 * d2 < 0.0 {
                    card.inflection_count += 1;
                }
                card.total_arc_length += (1.0 + d1 * d1).sqrt() * dx;
            }
            prev_d2 = d2;
        }
        card
    }
}

// ── B样条 ───────────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct BSpline {
    pub knots: Vec<f64>,
    pub control_points: Vec<f64>,
    pub degree: usize,
}

impl BSpline {
    pub fn new(knots: Vec<f64>, control_points: Vec<f64>, degree: usize) -> Self {
        BSpline {
            knots,
            control_points,
            degree,
        }
    }

    pub fn basis(knots: &[f64], i: usize, p: usize, t: f64) -> f64 {
        if p == 0 {
            return if t >= knots[i] && t < knots[i + 1] {
                1.0
            } else {
                0.0
            };
        }
        let mut left = 0.0;
        let mut right = 0.0;
        let d1 = knots[i + p] - knots[i];
        let d2 = knots[i + p + 1] - knots[i + 1];
        if d1.abs() > 1e-300 {
            left = (t - knots[i]) / d1 * Self::basis(knots, i, p - 1, t);
        }
        if d2.abs() > 1e-300 {
            right = (knots[i + p + 1] - t) / d2 * Self::basis(knots, i + 1, p - 1, t);
        }
        left + right
    }

    pub fn eval(&self, t: f64) -> f64 {
        let mut result = 0.0;
        for i in 0..self.control_points.len() {
            result += self.control_points[i] * Self::basis(&self.knots, i, self.degree, t);
        }
        result
    }
}

// ── Bezier曲线 ──────────────────────────────────────────────────────────────

#[derive(Debug, Clone)]
pub struct Bezier {
    pub cx: Vec<f64>,
    pub cy: Vec<f64>,
}

impl Bezier {
    pub fn new(cx: Vec<f64>, cy: Vec<f64>) -> Self {
        Bezier { cx, cy }
    }

    /// de Casteljau算法求值
    pub fn eval(&self, t: f64) -> (f64, f64) {
        let n = self.cx.len();
        let mut tmpx = self.cx.clone();
        let mut tmpy = self.cy.clone();
        for r in 1..n {
            for i in 0..n - r {
                tmpx[i] = (1.0 - t) * tmpx[i] + t * tmpx[i + 1];
                tmpy[i] = (1.0 - t) * tmpy[i] + t * tmpy[i + 1];
            }
        }
        (tmpx[0], tmpy[0])
    }

    /// 在参数t处分裂为两条Bezier曲线
    pub fn split(&self, t: f64) -> (Bezier, Bezier) {
        let n = self.cx.len();
        let mut tmpx = self.cx.clone();
        let mut tmpy = self.cy.clone();
        let mut lx = vec![0.0; n];
        let mut ly = vec![0.0; n];
        let mut rx = vec![0.0; n];
        let mut ry = vec![0.0; n];
        lx[0] = tmpx[0];
        ly[0] = tmpy[0];
        rx[n - 1] = tmpx[n - 1];
        ry[n - 1] = tmpy[n - 1];
        for r in 1..n {
            for i in 0..n - r {
                tmpx[i] = (1.0 - t) * tmpx[i] + t * tmpx[i + 1];
                tmpy[i] = (1.0 - t) * tmpy[i] + t * tmpy[i + 1];
            }
            lx[r] = tmpx[0];
            ly[r] = tmpy[0];
            rx[n - 1 - r] = tmpx[n - 1 - r];
            ry[n - 1 - r] = tmpy[n - 1 - r];
        }
        (Bezier::new(lx, ly), Bezier::new(rx, ry))
    }
}

// ── Tests ───────────────────────────────────────────────────────────────────

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cubic_spline_linear() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![0.0, 1.0, 2.0, 3.0];
        let sp = CubicSpline::new(&x, &y, BoundaryCondition::Natural);
        assert!((sp.eval(1.5) - 1.5).abs() < 1e-10);
    }

    #[test]
    fn cubic_spline_quadratic() {
        let x = vec![0.0, 1.0, 2.0, 3.0, 4.0];
        let y: Vec<f64> = x.iter().map(|&xi| xi * xi).collect();
        let sp = CubicSpline::new(&x, &y, BoundaryCondition::Natural);
        assert!((sp.eval(2.5) - 6.25).abs() < 0.5);
    }

    #[test]
    fn cubic_spline_deriv() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![0.0, 1.0, 4.0, 9.0];
        let sp = CubicSpline::new(&x, &y, BoundaryCondition::Natural);
        let d = sp.deriv(1.5);
        assert!(d > 0.0); // should be positive for increasing function
    }

    #[test]
    fn cubic_spline_integrate() {
        let x = vec![0.0, 1.0, 2.0];
        let y = vec![0.0, 1.0, 0.0]; // triangle-ish
        let sp = CubicSpline::new(&x, &y, BoundaryCondition::Natural);
        let area = sp.integrate(0.0, 2.0);
        assert!(area > 0.0);
    }

    #[test]
    fn curvature_card_basic() {
        let x = vec![0.0, 1.0, 2.0, 3.0];
        let y = vec![0.0, 1.0, 0.0, 1.0];
        let sp = CubicSpline::new(&x, &y, BoundaryCondition::Natural);
        let card = sp.curvature_card();
        assert!(card.max_curvature > 0.0);
        assert!(card.total_arc_length > 0.0);
    }

    #[test]
    fn bezier_endpoints() {
        let bz = Bezier::new(vec![0.0, 1.0, 2.0], vec![0.0, 2.0, 0.0]);
        let (x0, y0) = bz.eval(0.0);
        let (x1, y1) = bz.eval(1.0);
        assert!((x0 - 0.0).abs() < 1e-12);
        assert!((y0 - 0.0).abs() < 1e-12);
        assert!((x1 - 2.0).abs() < 1e-12);
        assert!((y1 - 0.0).abs() < 1e-12);
    }

    #[test]
    fn bezier_midpoint() {
        let bz = Bezier::new(vec![0.0, 1.0, 2.0], vec![0.0, 2.0, 0.0]);
        let (x, y) = bz.eval(0.5);
        assert!((x - 1.0).abs() < 1e-12);
        assert!((y - 1.0).abs() < 1e-12);
    }

    #[test]
    fn bezier_split() {
        let bz = Bezier::new(vec![0.0, 1.0, 2.0], vec![0.0, 2.0, 0.0]);
        let (left, right) = bz.split(0.5);
        let (lx, ly) = left.eval(1.0);
        let (rx, ry) = right.eval(0.0);
        assert!((lx - rx).abs() < 1e-10);
        assert!((ly - ry).abs() < 1e-10);
    }

    #[test]
    fn bspline_basic() {
        let knots = vec![0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0];
        let ctrl = vec![0.0, 1.0, 1.0, 0.0];
        let bs = BSpline::new(knots, ctrl, 3);
        let v = bs.eval(0.5);
        assert!(v > 0.0 && v < 1.5);
    }
}
