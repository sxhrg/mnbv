const std = @import("std");
const math = std.math;
const testing = std.testing;

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

pub const ScalarFn = *const fn (f64) f64;

pub const RootResult = struct {
    root: f64,
    iterations: u32,
    converged: bool,
};

// ---------------------------------------------------------------------------
// 1. Bisection method
// ---------------------------------------------------------------------------

pub fn bisection(f: ScalarFn, a_in: f64, b_in: f64, tol: f64, max_iter: u32) RootResult {
    var a = a_in;
    var b = b_in;
    var fa = f(a);
    var iter: u32 = 0;

    if (fa * f(b) > 0.0) {
        return .{ .root = math.nan(f64), .iterations = 0, .converged = false };
    }

    while (iter < max_iter) : (iter += 1) {
        const mid = 0.5 * (a + b);
        const fm = f(mid);

        if (@abs(fm) < tol or (b - a) * 0.5 < tol) {
            return .{ .root = mid, .iterations = iter + 1, .converged = true };
        }

        if (fa * fm < 0.0) {
            b = mid;
        } else {
            a = mid;
            fa = fm;
        }
    }

    return .{ .root = 0.5 * (a + b), .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 2. Regula Falsi (false position)
// ---------------------------------------------------------------------------

pub fn regulaFalsi(f: ScalarFn, a_in: f64, b_in: f64, tol: f64, max_iter: u32) RootResult {
    var a = a_in;
    var b = b_in;
    var fa = f(a);
    var fb = f(b);

    if (fa * fb > 0.0) {
        return .{ .root = math.nan(f64), .iterations = 0, .converged = false };
    }

    var iter: u32 = 0;
    while (iter < max_iter) : (iter += 1) {
        const c = (a * fb - b * fa) / (fb - fa);
        const fc = f(c);

        if (@abs(fc) < tol) {
            return .{ .root = c, .iterations = iter + 1, .converged = true };
        }

        if (fa * fc < 0.0) {
            b = c;
            fb = fc;
        } else {
            a = c;
            fa = fc;
        }
    }

    const c = (a * fb - b * fa) / (fb - fa);
    return .{ .root = c, .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 3. Newton-Raphson
// ---------------------------------------------------------------------------

pub fn newton(f: ScalarFn, df: ScalarFn, x0: f64, tol: f64, max_iter: u32) RootResult {
    var x = x0;
    var iter: u32 = 0;

    while (iter < max_iter) : (iter += 1) {
        const fx = f(x);
        if (@abs(fx) < tol) {
            return .{ .root = x, .iterations = iter + 1, .converged = true };
        }

        const dfx = df(x);
        if (@abs(dfx) < 1e-15) {
            return .{ .root = x, .iterations = iter + 1, .converged = false };
        }

        x -= fx / dfx;
    }

    return .{ .root = x, .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 4. Secant method
// ---------------------------------------------------------------------------

pub fn secant(f: ScalarFn, x0: f64, x1: f64, tol: f64, max_iter: u32) RootResult {
    var xp = x0;
    var xc = x1;
    var fp = f(xp);
    var fc = f(xc);
    var iter: u32 = 0;

    while (iter < max_iter) : (iter += 1) {
        if (@abs(fc) < tol) {
            return .{ .root = xc, .iterations = iter + 1, .converged = true };
        }

        const denom = fc - fp;
        if (@abs(denom) < 1e-15) {
            return .{ .root = xc, .iterations = iter + 1, .converged = false };
        }

        const xn = xc - fc * (xc - xp) / denom;
        xp = xc;
        fp = fc;
        xc = xn;
        fc = f(xc);
    }

    return .{ .root = xc, .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 5. Brent's method
// ---------------------------------------------------------------------------

pub fn brent(f: ScalarFn, a_in: f64, b_in: f64, tol: f64, max_iter: u32) RootResult {
    var a = a_in;
    var b = b_in;
    var fa = f(a);
    var fb = f(b);

    if (fa * fb > 0.0) {
        return .{ .root = math.nan(f64), .iterations = 0, .converged = false };
    }

    if (@abs(fa) < @abs(fb)) {
        std.mem.swap(f64, &a, &b);
        std.mem.swap(f64, &fa, &fb);
    }

    var c = a;
    var fc = fa;
    var mflag = true;
    var d: f64 = 0.0;
    var iter: u32 = 0;

    while (iter < max_iter) : (iter += 1) {
        if (@abs(fb) < tol or @abs(b - a) < tol) {
            return .{ .root = b, .iterations = iter + 1, .converged = true };
        }

        var s: f64 = undefined;

        if (@abs(fa - fc) > 1e-15 and @abs(fb - fc) > 1e-15) {
            // Inverse quadratic interpolation
            s = a * fb * fc / ((fa - fb) * (fa - fc)) +
                b * fa * fc / ((fb - fa) * (fb - fc)) +
                c * fa * fb / ((fc - fa) * (fc - fb));
        } else {
            // Secant
            s = b - fb * (b - a) / (fb - fa);
        }

        const cond1 = blk: {
            const lo = @min((3.0 * a + b) / 4.0, b);
            const hi = @max((3.0 * a + b) / 4.0, b);
            break :blk s < lo or s > hi;
        };
        const cond2 = mflag and @abs(s - b) >= @abs(b - c) * 0.5;
        const cond3 = !mflag and @abs(s - b) >= @abs(c - d) * 0.5;
        const cond4 = mflag and @abs(b - c) < tol;
        const cond5 = !mflag and @abs(c - d) < tol;

        if (cond1 or cond2 or cond3 or cond4 or cond5) {
            s = 0.5 * (a + b);
            mflag = true;
        } else {
            mflag = false;
        }

        const fs = f(s);
        d = c;
        c = b;
        fc = fb;

        if (fa * fs < 0.0) {
            b = s;
            fb = fs;
        } else {
            a = s;
            fa = fs;
        }

        if (@abs(fa) < @abs(fb)) {
            std.mem.swap(f64, &a, &b);
            std.mem.swap(f64, &fa, &fb);
        }
    }

    return .{ .root = b, .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 6. Ridders' method
// ---------------------------------------------------------------------------

pub fn ridders(f: ScalarFn, a_in: f64, b_in: f64, tol: f64, max_iter: u32) RootResult {
    var a = a_in;
    var b = b_in;
    var fa = f(a);
    var fb = f(b);

    if (fa * fb > 0.0) {
        return .{ .root = math.nan(f64), .iterations = 0, .converged = false };
    }

    var iter: u32 = 0;
    while (iter < max_iter) : (iter += 1) {
        const mid = 0.5 * (a + b);
        const fm = f(mid);

        const s_sq = fm * fm - fa * fb;
        if (s_sq < 0.0) {
            return .{ .root = mid, .iterations = iter + 1, .converged = false };
        }
        const s = @sqrt(s_sq);
        if (s == 0.0) {
            return .{ .root = mid, .iterations = iter + 1, .converged = true };
        }

        const sign: f64 = if (fa - fb > 0.0) 1.0 else -1.0;
        const xnew = mid + (mid - a) * sign * fm / s;
        const fnew = f(xnew);

        if (@abs(fnew) < tol) {
            return .{ .root = xnew, .iterations = iter + 1, .converged = true };
        }

        // Update bracket
        if (fm * fnew < 0.0) {
            if (mid < xnew) {
                a = mid;
                fa = fm;
                b = xnew;
                fb = fnew;
            } else {
                a = xnew;
                fa = fnew;
                b = mid;
                fb = fm;
            }
        } else if (fa * fnew < 0.0) {
            b = xnew;
            fb = fnew;
        } else {
            a = xnew;
            fa = fnew;
        }

        if (@abs(b - a) < tol) {
            return .{ .root = 0.5 * (a + b), .iterations = iter + 1, .converged = true };
        }
    }

    return .{ .root = 0.5 * (a + b), .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 7. Halley's method (cubic convergence)
// ---------------------------------------------------------------------------

pub fn halley(f: ScalarFn, df: ScalarFn, d2f: ScalarFn, x0: f64, tol: f64, max_iter: u32) RootResult {
    var x = x0;
    var iter: u32 = 0;

    while (iter < max_iter) : (iter += 1) {
        const fx = f(x);
        if (@abs(fx) < tol) {
            return .{ .root = x, .iterations = iter + 1, .converged = true };
        }

        const dfx = df(x);
        const d2fx = d2f(x);

        const denom = 2.0 * dfx * dfx - fx * d2fx;
        if (@abs(denom) < 1e-15) {
            return .{ .root = x, .iterations = iter + 1, .converged = false };
        }

        x -= 2.0 * fx * dfx / denom;
    }

    return .{ .root = x, .iterations = max_iter, .converged = false };
}

// ---------------------------------------------------------------------------
// 8. Fixed-point iteration
// ---------------------------------------------------------------------------

pub fn fixedPoint(g: ScalarFn, x0: f64, tol: f64, max_iter: u32) RootResult {
    var x = x0;
    var iter: u32 = 0;

    while (iter < max_iter) : (iter += 1) {
        const xnew = g(x);
        if (@abs(xnew - x) < tol) {
            return .{ .root = xnew, .iterations = iter + 1, .converged = true };
        }
        x = xnew;
    }

    return .{ .root = x, .iterations = max_iter, .converged = false };
}

// ===========================================================================
// C-ABI exports
// ===========================================================================

export fn hala_bisection(f: *const fn (f64) callconv(.C) f64, a: f64, b: f64, tol: f64, max_iter: u32, out_root: *f64, out_iter: *u32, out_converged: *bool) void {
    const wrapper = struct {
        var c_fn: *const fn (f64) callconv(.C) f64 = undefined;
        fn call(x: f64) f64 {
            return c_fn(x);
        }
    };
    wrapper.c_fn = f;
    const r = bisection(&wrapper.call, a, b, tol, max_iter);
    out_root.* = r.root;
    out_iter.* = r.iterations;
    out_converged.* = r.converged;
}

export fn hala_newton(f: *const fn (f64) callconv(.C) f64, df: *const fn (f64) callconv(.C) f64, x0: f64, tol: f64, max_iter: u32, out_root: *f64, out_iter: *u32, out_converged: *bool) void {
    const f_wrap = struct {
        var c_fn: *const fn (f64) callconv(.C) f64 = undefined;
        fn call(x: f64) f64 {
            return c_fn(x);
        }
    };
    const df_wrap = struct {
        var c_fn: *const fn (f64) callconv(.C) f64 = undefined;
        fn call(x: f64) f64 {
            return c_fn(x);
        }
    };
    f_wrap.c_fn = f;
    df_wrap.c_fn = df;
    const r = newton(&f_wrap.call, &df_wrap.call, x0, tol, max_iter);
    out_root.* = r.root;
    out_iter.* = r.iterations;
    out_converged.* = r.converged;
}

export fn hala_brent(f: *const fn (f64) callconv(.C) f64, a: f64, b: f64, tol: f64, max_iter: u32, out_root: *f64, out_iter: *u32, out_converged: *bool) void {
    const wrapper = struct {
        var c_fn: *const fn (f64) callconv(.C) f64 = undefined;
        fn call(x: f64) f64 {
            return c_fn(x);
        }
    };
    wrapper.c_fn = f;
    const r = brent(&wrapper.call, a, b, tol, max_iter);
    out_root.* = r.root;
    out_iter.* = r.iterations;
    out_converged.* = r.converged;
}

// ===========================================================================
// Tests
// ===========================================================================

// f(x) = x^2 - 2,  root = sqrt(2) ~ 1.41421356...
fn testFn(x: f64) f64 {
    return x * x - 2.0;
}

fn testDfn(x: f64) f64 {
    return 2.0 * x;
}

fn testD2fn(_: f64) f64 {
    return 2.0;
}

// g(x) = 0.5*(x + 2/x)  converges to sqrt(2)
fn testFixedG(x: f64) f64 {
    return 0.5 * (x + 2.0 / x);
}

const sqrt2 = 1.4142135623730951;
const eps = 1e-10;

test "bisection finds sqrt(2)" {
    const r = bisection(&testFn, 1.0, 2.0, 1e-12, 100);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "regulaFalsi finds sqrt(2)" {
    const r = regulaFalsi(&testFn, 1.0, 2.0, 1e-12, 100);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "newton finds sqrt(2)" {
    const r = newton(&testFn, &testDfn, 1.5, 1e-12, 50);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "secant finds sqrt(2)" {
    const r = secant(&testFn, 1.0, 2.0, 1e-12, 50);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "brent finds sqrt(2)" {
    const r = brent(&testFn, 1.0, 2.0, 1e-12, 100);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "ridders finds sqrt(2)" {
    const r = ridders(&testFn, 1.0, 2.0, 1e-12, 100);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "halley finds sqrt(2)" {
    const r = halley(&testFn, &testDfn, &testD2fn, 1.5, 1e-12, 50);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "fixedPoint finds sqrt(2)" {
    const r = fixedPoint(&testFixedG, 1.0, 1e-12, 100);
    try testing.expect(r.converged);
    try testing.expectApproxEqAbs(sqrt2, r.root, eps);
}

test "bisection rejects same-sign bracket" {
    const r = bisection(&testFn, 2.0, 3.0, 1e-12, 100);
    try testing.expect(!r.converged);
    try testing.expect(math.isNan(r.root));
}
