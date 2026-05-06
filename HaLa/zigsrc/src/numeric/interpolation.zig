const std = @import("std");
const math = std.math;
const testing = std.testing;

// ============================================================================
// Helper: Tridiagonal solver (Thomas algorithm)
// Solves A*x = d where A is tridiagonal with diagonals (a, b, c).
// a[0] and c[n-1] are unused. Modifies c_buf and d_buf in place.
// ============================================================================

fn thomasSolve(
    n: usize,
    a: []const f64, // lower diagonal
    b: []const f64, // main diagonal
    c: []const f64, // upper diagonal
    d: []const f64, // rhs
    c_buf: []f64, // scratch for modified upper diagonal
    d_buf: []f64, // scratch for modified rhs, becomes solution
) void {
    // Forward sweep
    c_buf[0] = c[0] / b[0];
    d_buf[0] = d[0] / b[0];
    var i: usize = 1;
    while (i < n) : (i += 1) {
        const m = a[i] / (b[i] - a[i] * c_buf[i - 1]);
        c_buf[i] = c[i] / (b[i] - a[i] * c_buf[i - 1]);
        d_buf[i] = (d[i] - a[i] * d_buf[i - 1]) / (b[i] - a[i] * c_buf[i - 1]);
        _ = m;
    }
    // Back substitution
    i = n - 1;
    while (i > 0) : (i -= 1) {
        d_buf[i - 1] = d_buf[i - 1] - c_buf[i - 1] * d_buf[i];
    }
}

// ============================================================================
// Binary search: find index i such that xs[i] <= x < xs[i+1]
// Clamps to valid range [0, n-2].
// ============================================================================

fn findInterval(xs: []const f64, x: f64) usize {
    const n = xs.len;
    if (n < 2) return 0;
    if (x <= xs[0]) return 0;
    if (x >= xs[n - 1]) return n - 2;

    var lo: usize = 0;
    var hi: usize = n - 1;
    while (lo + 1 < hi) {
        const mid = lo + (hi - lo) / 2;
        if (xs[mid] <= x) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return lo;
}

// ============================================================================
// 1. Linear interpolation — piecewise linear with binary search
// ============================================================================

pub fn linear(x: f64, xs: []const f64, ys: []const f64) f64 {
    std.debug.assert(xs.len == ys.len);
    std.debug.assert(xs.len >= 2);

    const i = findInterval(xs, x);
    const dx = xs[i + 1] - xs[i];
    if (dx == 0.0) return ys[i];
    const t = (x - xs[i]) / dx;
    return ys[i] * (1.0 - t) + ys[i + 1] * t;
}

// ============================================================================
// 2. Lagrange interpolation — barycentric form (Type 2)
// ============================================================================

pub fn lagrange(x: f64, xs: []const f64, ys: []const f64) f64 {
    const n = xs.len;
    std.debug.assert(n == ys.len);
    std.debug.assert(n >= 1);

    // Compute barycentric weights
    var weights: [128]f64 = undefined;
    std.debug.assert(n <= 128);

    for (0..n) |j| {
        var w: f64 = 1.0;
        for (0..n) |m| {
            if (m != j) {
                w *= (xs[j] - xs[m]);
            }
        }
        weights[j] = 1.0 / w;
    }

    // Evaluate using barycentric formula
    var numerator: f64 = 0.0;
    var denominator: f64 = 0.0;
    for (0..n) |j| {
        const diff = x - xs[j];
        if (@abs(diff) < 1e-15) return ys[j]; // exact node hit
        const term = weights[j] / diff;
        numerator += term * ys[j];
        denominator += term;
    }
    return numerator / denominator;
}

// ============================================================================
// 3. Newton's divided differences + Horner evaluation
// ============================================================================

pub fn newton(x: f64, xs: []const f64, ys: []const f64) f64 {
    const n = xs.len;
    std.debug.assert(n == ys.len);
    std.debug.assert(n >= 1);
    std.debug.assert(n <= 128);

    // Build divided difference table (only need top row)
    var dd: [128]f64 = undefined;
    for (0..n) |i| {
        dd[i] = ys[i];
    }

    var coeffs: [128]f64 = undefined;
    coeffs[0] = dd[0];

    var k: usize = 1;
    while (k < n) : (k += 1) {
        // Update dd table in-place from right to left
        var i: usize = n - 1;
        while (i >= k) : (i -= 1) {
            dd[i] = (dd[i] - dd[i - 1]) / (xs[i] - xs[i - k]);
            if (i == k) break;
        }
        coeffs[k] = dd[k];
    }

    // Horner evaluation: p(x) = c[0] + (x-x0)(c[1] + (x-x1)(c[2] + ...))
    var result: f64 = coeffs[n - 1];
    var i: usize = n - 1;
    while (i > 0) : (i -= 1) {
        result = result * (x - xs[i - 1]) + coeffs[i - 1];
    }
    return result;
}

// ============================================================================
// 4. Cubic spline (natural boundary conditions)
// ============================================================================

pub const CubicSpline = struct {
    const MAX_N: usize = 256;

    n: usize,
    xs: []const f64,
    // Coefficients for each segment: S_i(x) = a_i + b_i*(x-x_i) + c_i*(x-x_i)^2 + d_i*(x-x_i)^3
    a: [MAX_N]f64,
    b: [MAX_N]f64,
    c: [MAX_N]f64,
    d: [MAX_N]f64,

    pub fn init(xs: []const f64, ys: []const f64) CubicSpline {
        const n = xs.len;
        std.debug.assert(n == ys.len);
        std.debug.assert(n >= 2);
        std.debug.assert(n <= MAX_N);

        var self: CubicSpline = undefined;
        self.n = n;
        self.xs = xs;

        for (0..n) |i| {
            self.a[i] = ys[i];
        }

        if (n == 2) {
            // Degenerate: just linear
            const dx = xs[1] - xs[0];
            self.b[0] = (ys[1] - ys[0]) / dx;
            self.c[0] = 0.0;
            self.d[0] = 0.0;
            return self;
        }

        const m = n - 1; // number of segments

        // h[i] = xs[i+1] - xs[i]
        var h: [MAX_N]f64 = undefined;
        for (0..m) |i| {
            h[i] = xs[i + 1] - xs[i];
        }

        // Set up tridiagonal system for c[] (second derivatives / 2)
        // Interior equations: h[i-1]*c[i-1] + 2*(h[i-1]+h[i])*c[i] + h[i]*c[i+1] = 3*((ys[i+1]-ys[i])/h[i] - (ys[i]-ys[i-1])/h[i-1])
        // Natural BC: c[0] = 0, c[n-1] = 0
        // We solve for c[1..n-2] (interior points)

        const interior = n - 2;
        if (interior == 0) {
            // n == 2 handled above, n == 3 means 1 interior point
            // Actually n=2 is handled, so interior >= 1 here
        }

        var lower: [MAX_N]f64 = undefined;
        var diag: [MAX_N]f64 = undefined;
        var upper: [MAX_N]f64 = undefined;
        var rhs: [MAX_N]f64 = undefined;
        var c_scratch: [MAX_N]f64 = undefined;
        var d_scratch: [MAX_N]f64 = undefined;

        for (0..interior) |i| {
            const idx = i + 1; // actual index in xs
            lower[i] = h[idx - 1];
            diag[i] = 2.0 * (h[idx - 1] + h[idx]);
            upper[i] = h[idx];
            rhs[i] = 3.0 * ((ys[idx + 1] - ys[idx]) / h[idx] - (ys[idx] - ys[idx - 1]) / h[idx - 1]);
        }

        thomasSolve(interior, &lower, &diag, &upper, &rhs, &c_scratch, &d_scratch);

        // Assemble c array with natural BC
        self.c[0] = 0.0;
        for (0..interior) |i| {
            self.c[i + 1] = d_scratch[i];
        }
        self.c[n - 1] = 0.0;

        // Compute b and d from c
        for (0..m) |i| {
            self.d[i] = (self.c[i + 1] - self.c[i]) / (3.0 * h[i]);
            self.b[i] = (ys[i + 1] - ys[i]) / h[i] - h[i] * (2.0 * self.c[i] + self.c[i + 1]) / 3.0;
        }

        return self;
    }

    pub fn eval(self: *const CubicSpline, x: f64) f64 {
        const i = findInterval(self.xs, x);
        const dx = x - self.xs[i];
        return self.a[i] + dx * (self.b[i] + dx * (self.c[i] + dx * self.d[i]));
    }
};

// ============================================================================
// 5. Hermite interpolation (cubic Hermite with derivative data)
// ============================================================================

pub fn hermite(x: f64, xs: []const f64, ys: []const f64, dys: []const f64) f64 {
    const n = xs.len;
    std.debug.assert(n == ys.len);
    std.debug.assert(n == dys.len);
    std.debug.assert(n >= 2);

    const i = findInterval(xs, x);
    const dx = xs[i + 1] - xs[i];
    if (dx == 0.0) return ys[i];

    const t = (x - xs[i]) / dx;
    const t2 = t * t;
    const t3 = t2 * t;

    // Hermite basis functions
    const h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
    const h10 = t3 - 2.0 * t2 + t;
    const h01 = -2.0 * t3 + 3.0 * t2;
    const h11 = t3 - t2;

    return h00 * ys[i] + h10 * dx * dys[i] + h01 * ys[i + 1] + h11 * dx * dys[i + 1];
}

// ============================================================================
// 6. B-spline evaluation (Cox-de Boor recursion)
// ============================================================================

pub fn bsplineBasis(i: usize, k: usize, t: f64, knots: []const f64) f64 {
    if (k == 1) {
        // Order 1 (degree 0): piecewise constant
        if (t >= knots[i] and t < knots[i + 1]) {
            return 1.0;
        }
        return 0.0;
    }

    var result: f64 = 0.0;

    const denom1 = knots[i + k - 1] - knots[i];
    if (denom1 > 0.0) {
        result += (t - knots[i]) / denom1 * bsplineBasis(i, k - 1, t, knots);
    }

    const denom2 = knots[i + k] - knots[i + 1];
    if (denom2 > 0.0) {
        result += (knots[i + k] - t) / denom2 * bsplineBasis(i + 1, k - 1, t, knots);
    }

    return result;
}

pub fn bsplineEval(
    x: f64,
    control_points: []const f64,
    knots: []const f64,
    degree: usize,
) f64 {
    const n = control_points.len;
    const order = degree + 1;
    std.debug.assert(knots.len == n + order);

    var result: f64 = 0.0;
    for (0..n) |i| {
        result += control_points[i] * bsplineBasis(i, order, x, knots);
    }
    return result;
}

// ============================================================================
// 7. Chebyshev approximation
// ============================================================================

/// Compute n Chebyshev nodes on [a, b].
/// Caller provides output buffer; returns slice of length n.
pub fn chebyshevNodes(n: usize, a: f64, b: f64, out: []f64) []f64 {
    std.debug.assert(out.len >= n);
    for (0..n) |i| {
        const fi: f64 = @floatFromInt(i);
        const fn_f: f64 = @floatFromInt(n);
        const theta = math.pi * (fi + 0.5) / fn_f;
        out[i] = 0.5 * (a + b) + 0.5 * (b - a) * @cos(theta);
    }
    return out[0..n];
}

/// Evaluate Chebyshev series using Clenshaw recurrence.
/// coeffs[0..n] are the Chebyshev coefficients T_0, T_1, ..., T_{n-1}.
/// x is mapped from [a, b] to [-1, 1].
pub fn chebyshevInterp(x: f64, coeffs: []const f64, a: f64, b: f64) f64 {
    const n = coeffs.len;
    if (n == 0) return 0.0;
    if (n == 1) return coeffs[0];

    // Map x from [a, b] to [-1, 1]
    const t = (2.0 * x - (a + b)) / (b - a);

    // Clenshaw recurrence: evaluate sum of c_k * T_k(t)
    var b_k1: f64 = 0.0; // b_{k+1}
    var b_k2: f64 = 0.0; // b_{k+2}

    var i: usize = n - 1;
    while (i >= 1) : (i -= 1) {
        const b_new = 2.0 * t * b_k1 - b_k2 + coeffs[i];
        b_k2 = b_k1;
        b_k1 = b_new;
    }

    // Final step: k=0
    return coeffs[0] + t * b_k1 - b_k2;
}

// ============================================================================
// 8. PCHIP — Piecewise Cubic Hermite Interpolating Polynomial
//    Monotonicity-preserving interpolation (Fritsch-Carlson method)
// ============================================================================

pub fn pchip(x: f64, xs: []const f64, ys: []const f64) f64 {
    const n = xs.len;
    std.debug.assert(n == ys.len);
    std.debug.assert(n >= 2);
    std.debug.assert(n <= 256);

    if (n == 2) {
        // Linear fallback
        return linear(x, xs, ys);
    }

    // Compute slopes of each segment
    var delta: [256]f64 = undefined;
    for (0..n - 1) |i| {
        delta[i] = (ys[i + 1] - ys[i]) / (xs[i + 1] - xs[i]);
    }

    // Compute PCHIP derivatives at each node
    var d: [256]f64 = undefined;

    // Endpoints: one-sided shape-preserving
    d[0] = pchipEndSlope(delta[0], delta[1], xs[1] - xs[0], xs[2] - xs[1]);
    d[n - 1] = pchipEndSlope(delta[n - 2], delta[n - 3], xs[n - 1] - xs[n - 2], xs[n - 2] - xs[n - 3]);

    // Interior points
    for (1..n - 1) |i| {
        if (delta[i - 1] * delta[i] <= 0.0) {
            // Sign change or zero: set derivative to zero for monotonicity
            d[i] = 0.0;
        } else {
            // Weighted harmonic mean of adjacent slopes
            const h1 = xs[i] - xs[i - 1];
            const h2 = xs[i + 1] - xs[i];
            const w1 = 2.0 * h2 + h1;
            const w2 = h2 + 2.0 * h1;
            d[i] = (w1 + w2) / (w1 / delta[i - 1] + w2 / delta[i]);
        }
    }

    // Evaluate cubic Hermite with computed derivatives
    return hermite(x, xs, ys, d[0..n]);
}

fn pchipEndSlope(d1: f64, d2: f64, h1: f64, h2: f64) f64 {
    // Non-centered three-point formula, adjusted for shape preservation
    var s = ((2.0 * h1 + h2) * d1 - h1 * d2) / (h1 + h2);

    // Ensure monotonicity at endpoint
    if (s * d1 <= 0.0) {
        s = 0.0;
    } else if (d1 * d2 <= 0.0 and @abs(s) > 3.0 * @abs(d1)) {
        s = 3.0 * d1;
    }
    return s;
}

// ============================================================================
// C-ABI exports
// ============================================================================

export fn hala_interp_linear(x: f64, xs: [*]const f64, ys: [*]const f64, n: usize) f64 {
    return linear(x, xs[0..n], ys[0..n]);
}

export fn hala_interp_lagrange(x: f64, xs: [*]const f64, ys: [*]const f64, n: usize) f64 {
    return lagrange(x, xs[0..n], ys[0..n]);
}

export fn hala_interp_newton(x: f64, xs: [*]const f64, ys: [*]const f64, n: usize) f64 {
    return newton(x, xs[0..n], ys[0..n]);
}

export fn hala_interp_hermite(
    x: f64,
    xs: [*]const f64,
    ys: [*]const f64,
    dys: [*]const f64,
    n: usize,
) f64 {
    return hermite(x, xs[0..n], ys[0..n], dys[0..n]);
}

export fn hala_interp_bspline_basis(i: usize, k: usize, t: f64, knots: [*]const f64, n_knots: usize) f64 {
    return bsplineBasis(i, k, t, knots[0..n_knots]);
}

export fn hala_interp_bspline_eval(
    x: f64,
    cp: [*]const f64,
    n_cp: usize,
    knots: [*]const f64,
    n_knots: usize,
    degree: usize,
) f64 {
    _ = n_knots;
    return bsplineEval(x, cp[0..n_cp], knots[0 .. n_cp + degree + 1], degree);
}

export fn hala_interp_chebyshev(x: f64, coeffs: [*]const f64, n: usize, a: f64, b: f64) f64 {
    return chebyshevInterp(x, coeffs[0..n], a, b);
}

export fn hala_interp_pchip(x: f64, xs: [*]const f64, ys: [*]const f64, n: usize) f64 {
    return pchip(x, xs[0..n], ys[0..n]);
}

// ============================================================================
// Tests
// ============================================================================

const eps = 1e-10;

test "linear interpolation — midpoint" {
    const xs = [_]f64{ 0.0, 1.0, 2.0, 3.0 };
    const ys = [_]f64{ 0.0, 2.0, 4.0, 6.0 };
    const result = linear(1.5, &xs, &ys);
    try testing.expectApproxEqAbs(3.0, result, eps);
}

test "linear interpolation — exact node" {
    const xs = [_]f64{ 0.0, 1.0, 2.0 };
    const ys = [_]f64{ 10.0, 20.0, 30.0 };
    const result = linear(1.0, &xs, &ys);
    try testing.expectApproxEqAbs(20.0, result, eps);
}

test "lagrange interpolation — quadratic" {
    // f(x) = x^2, nodes at 0, 1, 2
    const xs = [_]f64{ 0.0, 1.0, 2.0 };
    const ys = [_]f64{ 0.0, 1.0, 4.0 };
    const result = lagrange(1.5, &xs, &ys);
    try testing.expectApproxEqAbs(2.25, result, eps);
}

test "newton interpolation — cubic polynomial" {
    // f(x) = x^3, nodes at 0, 1, 2, 3
    const xs = [_]f64{ 0.0, 1.0, 2.0, 3.0 };
    const ys = [_]f64{ 0.0, 1.0, 8.0, 27.0 };
    // Newton with 4 points should exactly reproduce a cubic
    const result = newton(1.5, &xs, &ys);
    try testing.expectApproxEqAbs(3.375, result, eps);
}

test "cubic spline — reproduces linear function" {
    const xs = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0 };
    const ys = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0 };
    const spline = CubicSpline.init(&xs, &ys);
    const result = spline.eval(2.5);
    try testing.expectApproxEqAbs(2.5, result, 1e-9);
}

test "cubic spline — quadratic data" {
    // Natural cubic spline on x^2 data
    const xs = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0 };
    const ys = [_]f64{ 0.0, 1.0, 4.0, 9.0, 16.0 };
    const spline = CubicSpline.init(&xs, &ys);
    // Should be close to 2.25 at x=1.5 (exact for quadratic with natural BC is approximate)
    const result = spline.eval(1.5);
    try testing.expectApproxEqAbs(2.25, result, 0.05);
}

test "hermite interpolation — cubic with derivatives" {
    // f(x) = x^3, f'(x) = 3x^2
    const xs = [_]f64{ 0.0, 1.0, 2.0 };
    const ys = [_]f64{ 0.0, 1.0, 8.0 };
    const dys = [_]f64{ 0.0, 3.0, 12.0 };
    const result = hermite(0.5, &xs, &ys, &dys);
    try testing.expectApproxEqAbs(0.125, result, 1e-9);
}

test "bspline basis — partition of unity" {
    // Uniform knots, degree 2 (order 3): basis functions should sum to 1 in interior
    const knots = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0, 5.0 };
    const t: f64 = 2.5;
    var sum: f64 = 0.0;
    for (0..3) |i| {
        sum += bsplineBasis(i, 3, t, &knots);
    }
    try testing.expectApproxEqAbs(1.0, sum, 1e-12);
}

test "chebyshev — constant and linear" {
    // Constant function: coeffs = [5.0]
    const c1 = [_]f64{5.0};
    try testing.expectApproxEqAbs(5.0, chebyshevInterp(0.3, &c1, -1.0, 1.0), eps);

    // Linear: T_0 = 1, T_1 = x => coeffs [2.0, 3.0] means 2 + 3x on [-1,1]
    const c2 = [_]f64{ 2.0, 3.0 };
    const val = chebyshevInterp(0.5, &c2, -1.0, 1.0);
    try testing.expectApproxEqAbs(3.5, val, eps);
}

test "pchip — monotone data stays monotone" {
    const xs = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0 };
    const ys = [_]f64{ 0.0, 1.0, 2.0, 3.0, 4.0 };
    // Evaluate at several interior points; result should be monotonically increasing
    var prev: f64 = -1.0;
    var i: usize = 0;
    while (i <= 40) : (i += 1) {
        const fi: f64 = @floatFromInt(i);
        const x = fi * 0.1;
        const y = pchip(x, &xs, &ys);
        try testing.expect(y >= prev - 1e-12);
        prev = y;
    }
}

test "thomas solver — simple 3x3 system" {
    // System: [2 1 0; 1 3 1; 0 1 2] * x = [1; 2; 3]
    const a = [_]f64{ 0.0, 1.0, 1.0 };
    const b = [_]f64{ 2.0, 3.0, 2.0 };
    const c = [_]f64{ 1.0, 1.0, 0.0 };
    const d = [_]f64{ 1.0, 2.0, 3.0 };
    var c_buf: [3]f64 = undefined;
    var d_buf: [3]f64 = undefined;
    thomasSolve(3, &a, &b, &c, &d, &c_buf, &d_buf);

    // Verify: A * x should equal d
    const x0 = d_buf[0];
    const x1 = d_buf[1];
    const x2 = d_buf[2];
    try testing.expectApproxEqAbs(1.0, 2.0 * x0 + 1.0 * x1, 1e-12);
    try testing.expectApproxEqAbs(2.0, 1.0 * x0 + 3.0 * x1 + 1.0 * x2, 1e-12);
    try testing.expectApproxEqAbs(3.0, 1.0 * x1 + 2.0 * x2, 1e-12);
}
