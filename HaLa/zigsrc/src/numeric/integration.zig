const std = @import("std");
const math = std.math;
const testing = std.testing;

// ===========================================================================
// Types
// ===========================================================================

pub const ScalarFn = *const fn (f64) f64;

pub const IntegrationResult = struct {
    value: f64,
    error_estimate: f64,
};

// ===========================================================================
// Part 1: Gauss quadrature nodes & weights (compile-time tables)
// ===========================================================================

// --- G7-K15 tables (Gauss 7-point / Kronrod 15-point) ---

const xgk = [8]f64{
    0.991455371120813,
    0.949107912342759,
    0.864864423359769,
    0.741531185599394,
    0.586087235467691,
    0.405845151377397,
    0.207784955007898,
    0.0,
};

const wg = [4]f64{
    0.129484966168870,
    0.279705391489277,
    0.381830050505119,
    0.417959183673469,
};

const wgk = [8]f64{
    0.022935322010529,
    0.063092092629979,
    0.104790010322250,
    0.140653259715525,
    0.169004726639267,
    0.190350578064785,
    0.204432940075298,
    0.209482141084728,
};

// --- Gauss-Legendre 5-point (for simpler quadrature) ---

const gl5_nodes = [5]f64{
    -0.906179845938664,
    -0.538469310105683,
    0.0,
    0.538469310105683,
    0.906179845938664,
};

const gl5_weights = [5]f64{
    0.236926885056189,
    0.478628670499366,
    0.568888888888889,
    0.478628670499366,
    0.236926885056189,
};

// ===========================================================================
// Part 2: One-dimensional integration
// ===========================================================================

// ---------------------------------------------------------------------------
// 2a. Composite trapezoid rule
// ---------------------------------------------------------------------------

pub fn trapezoid(f: ScalarFn, a: f64, b: f64, n: u32) f64 {
    const nn: f64 = @floatFromInt(n);
    const h = (b - a) / nn;

    var result = (f(a) + f(b)) * 0.5;
    var i: u32 = 1;
    while (i < n) : (i += 1) {
        const fi: f64 = @floatFromInt(i);
        result += f(a + fi * h);
    }
    return result * h;
}

// ---------------------------------------------------------------------------
// 2b. Composite Simpson rule
// ---------------------------------------------------------------------------

pub fn simpson(f: ScalarFn, a: f64, b: f64, n_in: u32) f64 {
    var n = n_in;
    if (n % 2 != 0) n += 1;

    const nn: f64 = @floatFromInt(n);
    const h = (b - a) / nn;

    var result = f(a) + f(b);

    var i: u32 = 1;
    while (i < n) : (i += 1) {
        const fi: f64 = @floatFromInt(i);
        const xi = a + fi * h;
        if (i % 2 == 1) {
            result += 4.0 * f(xi);
        } else {
            result += 2.0 * f(xi);
        }
    }
    return result * h / 3.0;
}

// ---------------------------------------------------------------------------
// 2c. Romberg integration
// ---------------------------------------------------------------------------

pub fn romberg(f: ScalarFn, a: f64, b: f64, tol: f64, max_steps: u32) IntegrationResult {
    const MAX = 20;
    const steps = if (max_steps > MAX) MAX else max_steps;

    var R: [MAX][MAX]f64 = undefined;
    var h = b - a;

    R[0][0] = h * (f(a) + f(b)) * 0.5;

    var i: u32 = 1;
    while (i < steps) : (i += 1) {
        h *= 0.5;
        const n: u32 = @as(u32, 1) << @intCast(i - 1); // 2^(i-1)

        var total: f64 = 0.0;
        var k: u32 = 1;
        while (k <= n) : (k += 1) {
            const fk: f64 = @floatFromInt(2 * k - 1);
            total += f(a + fk * h);
        }

        R[i][0] = R[i - 1][0] * 0.5 + h * total;

        // Richardson extrapolation
        var j: u32 = 1;
        while (j <= i) : (j += 1) {
            const fj: f64 = @floatFromInt(j);
            const factor = math.pow(f64, 4.0, fj);
            R[i][j] = (factor * R[i][j - 1] - R[i - 1][j - 1]) / (factor - 1.0);
        }

        if (i > 0) {
            const err = @abs(R[i][i] - R[i - 1][i - 1]);
            if (err < tol) {
                return .{ .value = R[i][i], .error_estimate = err };
            }
        }
    }

    const last = steps - 1;
    return .{
        .value = R[last][last],
        .error_estimate = @abs(R[last][last] - R[last - 1][last - 1]),
    };
}

// ---------------------------------------------------------------------------
// 2d. Gauss-Legendre quadrature (5-point, mapped to [a,b])
// ---------------------------------------------------------------------------

pub fn gaussLegendre(f: ScalarFn, a: f64, b: f64) f64 {
    const mid = (a + b) * 0.5;
    const half = (b - a) * 0.5;

    var result: f64 = 0.0;
    for (gl5_nodes, gl5_weights) |node, w| {
        result += w * f(mid + half * node);
    }
    return result * half;
}

// ---------------------------------------------------------------------------
// 2e. Single-interval Gauss-Kronrod G7-K15
// ---------------------------------------------------------------------------

fn gk15(f: ScalarFn, a: f64, b: f64) IntegrationResult {
    const mid = (a + b) * 0.5;
    const half = (b - a) * 0.5;

    var fv: [15]f64 = undefined;
    fv[7] = f(mid);

    var result_g = wg[3] * fv[7];
    var result_k = wgk[7] * fv[7];

    var i: usize = 0;
    while (i < 7) : (i += 1) {
        const x = half * xgk[i];
        fv[i] = f(mid - x);
        fv[14 - i] = f(mid + x);

        result_k += wgk[i] * (fv[i] + fv[14 - i]);

        if (i % 2 == 1) {
            result_g += wg[i / 2] * (fv[i] + fv[14 - i]);
        }
    }

    result_g *= half;
    result_k *= half;

    return .{
        .value = result_k,
        .error_estimate = @abs(result_k - result_g),
    };
}

// ---------------------------------------------------------------------------
// 2f. Adaptive Gauss-Kronrod (quad / integral)
// ---------------------------------------------------------------------------

pub fn quad(f: ScalarFn, a: f64, b: f64, tol: f64, max_depth: u32) IntegrationResult {
    return adaptiveGK(f, a, b, tol, max_depth, 0);
}

fn adaptiveGK(f: ScalarFn, a: f64, b: f64, tol: f64, max_depth: u32, depth: u32) IntegrationResult {
    const r = gk15(f, a, b);

    if (r.error_estimate < tol or depth >= max_depth) {
        return r;
    }

    const mid = (a + b) * 0.5;
    const r1 = adaptiveGK(f, a, mid, tol * 0.5, max_depth, depth + 1);
    const r2 = adaptiveGK(f, mid, b, tol * 0.5, max_depth, depth + 1);

    return .{
        .value = r1.value + r2.value,
        .error_estimate = r1.error_estimate + r2.error_estimate,
    };
}

// ---------------------------------------------------------------------------
// 2g. Adaptive Simpson
// ---------------------------------------------------------------------------

fn simpsonRule(f: ScalarFn, a: f64, b: f64) f64 {
    const mid = (a + b) * 0.5;
    return (b - a) / 6.0 * (f(a) + 4.0 * f(mid) + f(b));
}

pub fn adaptiveSimpson(f: ScalarFn, a: f64, b: f64, tol: f64, max_depth: u32) IntegrationResult {
    return adaptiveSimpsonRec(f, a, b, tol, max_depth, 0);
}

fn adaptiveSimpsonRec(f: ScalarFn, a: f64, b: f64, tol: f64, max_depth: u32, depth: u32) IntegrationResult {
    const whole = simpsonRule(f, a, b);
    const mid = (a + b) * 0.5;
    const left = simpsonRule(f, a, mid);
    const right = simpsonRule(f, mid, b);
    const err = @abs(left + right - whole) / 15.0;

    if (err < tol or depth >= max_depth) {
        return .{ .value = left + right, .error_estimate = err };
    }

    const r1 = adaptiveSimpsonRec(f, a, mid, tol * 0.5, max_depth, depth + 1);
    const r2 = adaptiveSimpsonRec(f, mid, b, tol * 0.5, max_depth, depth + 1);

    return .{
        .value = r1.value + r2.value,
        .error_estimate = r1.error_estimate + r2.error_estimate,
    };
}

// ---------------------------------------------------------------------------
// 2h. Clenshaw-Curtis integration
// ---------------------------------------------------------------------------

pub fn clenshawCurtis(f: ScalarFn, a: f64, b: f64, n: u32) IntegrationResult {
    const nn: f64 = @floatFromInt(n);
    const mid = (a + b) * 0.5;
    const half = (b - a) * 0.5;

    // Chebyshev nodes and function values
    const MAX_N = 128;
    const cap = if (n + 1 > MAX_N) MAX_N else n + 1;

    var fv: [MAX_N]f64 = undefined;
    var theta: [MAX_N]f64 = undefined;

    var j: u32 = 0;
    while (j < cap) : (j += 1) {
        const fj: f64 = @floatFromInt(j);
        theta[j] = math.pi * fj / nn;
        const x = @cos(theta[j]);
        fv[j] = f(mid + half * x);
    }
    fv[0] *= 0.5;
    fv[cap - 1] *= 0.5;

    // Chebyshev coefficients via DCT
    var c: [MAX_N]f64 = undefined;
    var k: u32 = 0;
    while (k < cap) : (k += 1) {
        var s: f64 = 0.0;
        var jj: u32 = 0;
        while (jj < cap) : (jj += 1) {
            const fk: f64 = @floatFromInt(k);
            s += fv[jj] * @cos(fk * theta[jj]);
        }
        c[k] = 2.0 / nn * s;
    }
    c[0] *= 0.5;
    c[cap - 1] *= 0.5;

    // Integration weights: integral of T_k over [-1,1]
    var result: f64 = 0.0;
    k = 0;
    while (k < cap) : (k += 2) {
        const fk: f64 = @floatFromInt(k);
        if (k == 0) {
            result += c[k] * 2.0;
        } else {
            result += c[k] * 2.0 / (1.0 - fk * fk);
        }
    }
    result *= half;

    // Error estimate from last even coefficient
    var err: f64 = 0.0;
    if (n > 2) {
        const fn2: f64 = @floatFromInt(n - 2);
        err = @abs(half * c[n - 2] * 2.0 / (1.0 - fn2 * fn2));
    }

    return .{ .value = result, .error_estimate = err };
}

// ---------------------------------------------------------------------------
// 2i. Tanh-sinh (double exponential) quadrature
// ---------------------------------------------------------------------------

pub fn tanhSinh(f: ScalarFn, a: f64, b: f64, tol: f64, max_level: u32) IntegrationResult {
    const mid = (a + b) * 0.5;
    const half = (b - a) * 0.5;

    var prev_result: f64 = 0.0;
    var h: f64 = 1.0;
    var err: f64 = math.inf(f64);

    var level: u32 = 0;
    var result: f64 = 0.0;
    while (level < max_level) : (level += 1) {
        result = 0.0;

        if (level == 0) {
            // t = 0 contribution
            result = f(mid) * (math.pi * 0.5);
        }

        var k: u32 = 1;
        while (k <= 1000) : (k += 1) {
            const fk: f64 = @floatFromInt(k);
            const t = fk * h;

            const sinh_t = math.sinh(t);
            const cosh_t = math.cosh(t);

            const exp_sinh = @exp(math.pi * 0.5 * sinh_t);
            const inv_exp = 1.0 / exp_sinh;
            const x = (exp_sinh - inv_exp) / (exp_sinh + inv_exp); // tanh

            if (@abs(x) >= 1.0 - 1e-15) break;

            const denom = (exp_sinh + inv_exp) * 0.5;
            const w = math.pi * 0.5 * cosh_t / (denom * denom);

            const x_pos = mid + half * x;
            const x_neg = mid - half * x;
            const f_pos = f(x_pos) * w * half;
            const f_neg = f(x_neg) * w * half;

            if (!math.isFinite(f_pos) or !math.isFinite(f_neg)) break;

            if (level == 0) {
                result += f_pos + f_neg;
            } else {
                if (k % 2 == 1) {
                    result += f_pos + f_neg;
                }
            }
        }

        result *= h;

        if (level > 0) {
            result = (prev_result + result) * 0.5;
        }

        if (level > 0) {
            err = @abs(result - prev_result);
            if (err < tol) {
                return .{ .value = result, .error_estimate = err };
            }
        }

        prev_result = result;
        h *= 0.5;
    }

    return .{ .value = result, .error_estimate = err };
}

// ===========================================================================
// Part 3: Infinite-interval integration
// ===========================================================================

/// Integrate f over (a, +inf) via t/(1-t) substitution mapped to [0,1].
pub fn quadSemiInf(f: ScalarFn, a: f64, tol: f64, max_depth: u32) IntegrationResult {
    const Wrapper = struct {
        var base: f64 = 0;
        var inner: ScalarFn = undefined;

        fn g(t: f64) f64 {
            if (t >= 1.0) return 0.0;
            const x = base + t / (1.0 - t);
            const jac = 1.0 / ((1.0 - t) * (1.0 - t));
            return inner(x) * jac;
        }
    };
    Wrapper.base = a;
    Wrapper.inner = f;
    return quad(&Wrapper.g, 0.0, 1.0, tol, max_depth);
}

// ===========================================================================
// Part 4: Oscillatory integration (Filon method)
// ===========================================================================

pub fn quadOscillatory(
    f: ScalarFn,
    a: f64,
    b: f64,
    omega: f64,
    comptime weight_sin: bool,
    tol: f64,
) IntegrationResult {
    if (omega == 0.0) {
        if (weight_sin) {
            return .{ .value = 0.0, .error_estimate = 0.0 };
        } else {
            return quad(f, a, b, tol, 50);
        }
    }

    const n: u32 = 100;
    const nn: f64 = @floatFromInt(n);
    const h = (b - a) / (2.0 * nn);
    const theta_val = omega * h;

    // Filon coefficients
    var alpha_f: f64 = undefined;
    var beta_f: f64 = undefined;
    var gamma_f: f64 = undefined;

    if (@abs(theta_val) < 0.1) {
        const t2 = theta_val * theta_val;
        const t4 = t2 * t2;
        const t3 = t2 * theta_val;
        const t5 = t4 * theta_val;
        alpha_f = 2.0 * t3 / 45.0 - 2.0 * t5 / 315.0;
        beta_f = 2.0 / 3.0 + 2.0 * t2 / 15.0 - 4.0 * t4 / 105.0;
        gamma_f = 4.0 / 3.0 - 2.0 * t2 / 15.0 + t4 / 210.0;
    } else {
        const st = @sin(theta_val);
        const ct = @cos(theta_val);
        const t3 = theta_val * theta_val * theta_val;
        alpha_f = (theta_val * theta_val + theta_val * st * ct - 2.0 * st * st) / t3;
        beta_f = 2.0 * (theta_val * (1.0 + ct * ct) - 2.0 * st * ct) / t3;
        gamma_f = 4.0 * (st - theta_val * ct) / t3;
    }

    // Evaluate f at 2n+1 nodes
    const MAX_PTS = 201;
    var xv: [MAX_PTS]f64 = undefined;
    var fvals: [MAX_PTS]f64 = undefined;
    const pts: u32 = 2 * n + 1;

    var i: u32 = 0;
    while (i < pts) : (i += 1) {
        const fi: f64 = @floatFromInt(i);
        xv[i] = a + fi * h;
        fvals[i] = f(xv[i]);
    }

    var result: f64 = 0.0;

    if (!weight_sin) {
        // cos weight
        var C_e: f64 = 0.0;
        var C_o: f64 = 0.0;
        var k: u32 = 0;
        while (k <= n) : (k += 1) {
            C_e += fvals[2 * k] * @cos(omega * xv[2 * k]);
        }
        k = 0;
        while (k < n) : (k += 1) {
            C_o += fvals[2 * k + 1] * @cos(omega * xv[2 * k + 1]);
        }
        C_e -= 0.5 * (fvals[0] * @cos(omega * a) + fvals[pts - 1] * @cos(omega * b));

        result = h * (alpha_f * (fvals[pts - 1] * @sin(omega * b) - fvals[0] * @sin(omega * a)) +
            beta_f * C_e + gamma_f * C_o);
    } else {
        // sin weight
        var S_e: f64 = 0.0;
        var S_o: f64 = 0.0;
        var k: u32 = 0;
        while (k <= n) : (k += 1) {
            S_e += fvals[2 * k] * @sin(omega * xv[2 * k]);
        }
        k = 0;
        while (k < n) : (k += 1) {
            S_o += fvals[2 * k + 1] * @sin(omega * xv[2 * k + 1]);
        }
        S_e -= 0.5 * (fvals[0] * @sin(omega * a) + fvals[pts - 1] * @sin(omega * b));

        result = h * (alpha_f * (fvals[0] * @cos(omega * a) - fvals[pts - 1] * @cos(omega * b)) +
            beta_f * S_e + gamma_f * S_o);
    }

    return .{ .value = result, .error_estimate = @abs(result) * tol };
}

// ===========================================================================
// Part 5: Singular integration
// ===========================================================================

// ---------------------------------------------------------------------------
// 5a. Cauchy principal value: P.V. integral_a^b f(x)/(x-c) dx
// ---------------------------------------------------------------------------

pub fn quadCauchyPV(f: ScalarFn, a: f64, b: f64, c: f64, tol: f64) IntegrationResult {
    // c must be in (a, b)
    if (c <= a or c >= b) {
        return .{ .value = math.nan(f64), .error_estimate = math.nan(f64) };
    }

    const fc = f(c);

    // Regularised integrand: (f(x) - f(c)) / (x - c)
    const Wrapper = struct {
        var singular_pt: f64 = 0;
        var fc_val: f64 = 0;
        var inner: ScalarFn = undefined;

        fn g(x: f64) f64 {
            const diff = x - singular_pt;
            if (@abs(diff) < 1e-15) {
                // L'Hopital approximation via central difference
                const hh = 1e-8;
                return (inner(singular_pt + hh) - inner(singular_pt - hh)) / (2.0 * hh);
            }
            return (inner(x) - fc_val) / diff;
        }
    };
    Wrapper.singular_pt = c;
    Wrapper.fc_val = fc;
    Wrapper.inner = f;

    const r = quad(&Wrapper.g, a, b, tol, 50);

    // Logarithmic part
    const log_part = fc * @log(@abs((b - c) / (c - a)));

    return .{
        .value = r.value + log_part,
        .error_estimate = r.error_estimate,
    };
}

// ---------------------------------------------------------------------------
// 5b. Singular integration via tanh-sinh on sub-intervals
// ---------------------------------------------------------------------------

pub fn quadSingular(
    f: ScalarFn,
    a: f64,
    b: f64,
    singular_point: f64,
    tol: f64,
) IntegrationResult {
    // Split at singular point and use tanh-sinh on each piece
    var result: f64 = 0.0;
    var err: f64 = 0.0;

    if (singular_point > a and singular_point < b) {
        const r1 = tanhSinh(f, a, singular_point, tol * 0.5, 10);
        const r2 = tanhSinh(f, singular_point, b, tol * 0.5, 10);
        result = r1.value + r2.value;
        err = r1.error_estimate + r2.error_estimate;
    } else {
        const r = tanhSinh(f, a, b, tol, 10);
        result = r.value;
        err = r.error_estimate;
    }

    return .{ .value = result, .error_estimate = err };
}

// ===========================================================================
// Tests
// ===========================================================================

fn sinFn(x: f64) f64 {
    return @sin(x);
}

fn identityFn(x: f64) f64 {
    return x;
}

fn quadraticFn(x: f64) f64 {
    return x * x;
}

fn expFn(x: f64) f64 {
    return @exp(-x);
}

fn constFn(_: f64) f64 {
    return 1.0;
}

test "trapezoid: integral of x from 0 to 1 = 0.5" {
    const result = trapezoid(&identityFn, 0.0, 1.0, 1000);
    try testing.expectApproxEqAbs(0.5, result, 1e-6);
}

test "simpson: integral of x^2 from 0 to 1 = 1/3" {
    const result = simpson(&quadraticFn, 0.0, 1.0, 100);
    try testing.expectApproxEqAbs(1.0 / 3.0, result, 1e-10);
}

test "romberg: integral of sin(x) from 0 to pi = 2" {
    const r = romberg(&sinFn, 0.0, math.pi, 1e-10, 20);
    try testing.expectApproxEqAbs(2.0, r.value, 1e-8);
}

test "gaussLegendre: integral of 1 from 0 to 1 = 1" {
    const result = gaussLegendre(&constFn, 0.0, 1.0);
    try testing.expectApproxEqAbs(1.0, result, 1e-12);
}

test "quad (adaptive GK): integral of sin(x) from 0 to pi = 2" {
    const r = quad(&sinFn, 0.0, math.pi, 1e-10, 50);
    try testing.expectApproxEqAbs(2.0, r.value, 1e-8);
}

test "adaptiveSimpson: integral of exp(-x) from 0 to 1" {
    const expected = 1.0 - @exp(-1.0);
    const r = adaptiveSimpson(&expFn, 0.0, 1.0, 1e-10, 50);
    try testing.expectApproxEqAbs(expected, r.value, 1e-8);
}

test "clenshawCurtis: integral of x^2 from -1 to 1 = 2/3" {
    const r = clenshawCurtis(&quadraticFn, -1.0, 1.0, 32);
    try testing.expectApproxEqAbs(2.0 / 3.0, r.value, 1e-6);
}

test "tanhSinh: integral of sin(x) from 0 to pi = 2" {
    const r = tanhSinh(&sinFn, 0.0, math.pi, 1e-8, 10);
    try testing.expectApproxEqAbs(2.0, r.value, 1e-4);
}
