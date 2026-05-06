const std = @import("std");
const math = std.math;
const testing = std.testing;
const Allocator = std.mem.Allocator;

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

/// ODE right-hand side: dydt = f(t, y)
/// Caller provides `dydt` slice; implementation writes into it.
pub const OdeFn = *const fn (t: f64, y: []const f64, dydt: []f64) void;

pub const OdeResult = struct {
    t: []f64,
    y: [][]f64,
    allocator: Allocator,

    pub fn deinit(self: *OdeResult) void {
        for (self.y) |row| {
            self.allocator.free(row);
        }
        self.allocator.free(self.y);
        self.allocator.free(self.t);
    }
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

fn allocSteps(allocator: Allocator, n_steps: usize, dim: usize) !struct { t: []f64, y: [][]f64 } {
    const t = try allocator.alloc(f64, n_steps);
    const y = try allocator.alloc([]f64, n_steps);
    var i: usize = 0;
    errdefer {
        for (y[0..i]) |row| allocator.free(row);
        allocator.free(y);
        allocator.free(t);
    }
    while (i < n_steps) : (i += 1) {
        y[i] = try allocator.alloc(f64, dim);
    }
    return .{ .t = t, .y = y };
}

fn copySlice(dst: []f64, src: []const f64) void {
    @memcpy(dst, src);
}

/// y_out = y + h * k
fn axpy(y_out: []f64, y: []const f64, h: f64, k: []const f64) void {
    for (y_out, y, k) |*o, yi, ki| {
        o.* = yi + h * ki;
    }
}

// ---------------------------------------------------------------------------
// 1. Forward Euler
// ---------------------------------------------------------------------------

pub fn euler(f: OdeFn, y0: []const f64, t_span: [2]f64, dt: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;
    const n_steps = @as(usize, @intFromFloat(@ceil((t_span[1] - t_span[0]) / dt))) + 1;

    var mem = try allocSteps(allocator, n_steps, dim);
    mem.t[0] = t_span[0];
    copySlice(mem.y[0], y0);

    const k = try allocator.alloc(f64, dim);
    defer allocator.free(k);

    var i: usize = 1;
    while (i < n_steps) : (i += 1) {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);
        f(t_cur, mem.y[i - 1], k);
        axpy(mem.y[i], mem.y[i - 1], h, k);
        mem.t[i] = t_cur + h;
    }

    return OdeResult{ .t = mem.t, .y = mem.y, .allocator = allocator };
}

// ---------------------------------------------------------------------------
// 2. Classical RK4
// ---------------------------------------------------------------------------

pub fn rk4(f: OdeFn, y0: []const f64, t_span: [2]f64, dt: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;
    const n_steps = @as(usize, @intFromFloat(@ceil((t_span[1] - t_span[0]) / dt))) + 1;

    var mem = try allocSteps(allocator, n_steps, dim);
    mem.t[0] = t_span[0];
    copySlice(mem.y[0], y0);

    const k1 = try allocator.alloc(f64, dim);
    defer allocator.free(k1);
    const k2 = try allocator.alloc(f64, dim);
    defer allocator.free(k2);
    const k3 = try allocator.alloc(f64, dim);
    defer allocator.free(k3);
    const k4 = try allocator.alloc(f64, dim);
    defer allocator.free(k4);
    const tmp = try allocator.alloc(f64, dim);
    defer allocator.free(tmp);

    var i: usize = 1;
    while (i < n_steps) : (i += 1) {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);
        const yc = mem.y[i - 1];

        f(t_cur, yc, k1);

        axpy(tmp, yc, 0.5 * h, k1);
        f(t_cur + 0.5 * h, tmp, k2);

        axpy(tmp, yc, 0.5 * h, k2);
        f(t_cur + 0.5 * h, tmp, k3);

        axpy(tmp, yc, h, k3);
        f(t_cur + h, tmp, k4);

        for (mem.y[i], yc, k1, k2, k3, k4) |*yn, yci, k1i, k2i, k3i, k4i| {
            yn.* = yci + (h / 6.0) * (k1i + 2.0 * k2i + 2.0 * k3i + k4i);
        }
        mem.t[i] = t_cur + h;
    }

    return OdeResult{ .t = mem.t, .y = mem.y, .allocator = allocator };
}

// ---------------------------------------------------------------------------
// 3. Dormand-Prince RK4(5) adaptive
// ---------------------------------------------------------------------------

pub fn rk45(f: OdeFn, y0: []const f64, t_span: [2]f64, tol: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;

    // Dormand-Prince coefficients
    const a2 = [_]f64{1.0 / 5.0};
    const a3 = [_]f64{ 3.0 / 40.0, 9.0 / 40.0 };
    const a4 = [_]f64{ 44.0 / 45.0, -56.0 / 15.0, 32.0 / 9.0 };
    const a5 = [_]f64{ 19372.0 / 6561.0, -25360.0 / 2187.0, 64448.0 / 6561.0, -212.0 / 729.0 };
    const a6 = [_]f64{ 9017.0 / 3168.0, -355.0 / 33.0, 46732.0 / 5247.0, 49.0 / 176.0, -5103.0 / 18656.0 };

    const b5 = [_]f64{ 35.0 / 384.0, 0.0, 500.0 / 1113.0, 125.0 / 192.0, -2187.0 / 6784.0, 11.0 / 84.0 };
    // Error coefficients (b5 - b4)
    const e = [_]f64{
        71.0 / 57600.0,
        0.0,
        -71.0 / 16695.0,
        71.0 / 1920.0,
        -17253.0 / 339200.0,
        22.0 / 525.0,
        -1.0 / 40.0,
    };

    // Dynamic arrays for output
    var t_list = std.ArrayList(f64).init(allocator);
    defer t_list.deinit();
    var y_list = std.ArrayList([]f64).init(allocator);
    defer {
        // Only free on error; on success ownership transfers to OdeResult
    }

    // Store initial condition
    const y0_copy = try allocator.alloc(f64, dim);
    copySlice(y0_copy, y0);
    try t_list.append(t_span[0]);
    try y_list.append(y0_copy);

    // Scratch buffers
    var k: [7][]f64 = undefined;
    var k_alloc_count: usize = 0;
    defer for (k[0..k_alloc_count]) |ki| allocator.free(ki);
    for (&k) |*ki| {
        ki.* = try allocator.alloc(f64, dim);
        k_alloc_count += 1;
    }
    const tmp = try allocator.alloc(f64, dim);
    defer allocator.free(tmp);

    var t_cur = t_span[0];
    var y_cur = try allocator.alloc(f64, dim);
    defer allocator.free(y_cur);
    copySlice(y_cur, y0);

    var h: f64 = (t_span[1] - t_span[0]) * 0.01; // initial step guess
    const h_min: f64 = 1e-12;
    const h_max: f64 = t_span[1] - t_span[0];

    while (t_cur < t_span[1] - h_min) {
        h = @min(h, t_span[1] - t_cur);

        // k1
        f(t_cur, y_cur, k[0]);

        // k2
        for (tmp, y_cur, k[0]) |*ti, yi, ki| ti.* = yi + h * a2[0] * ki;
        f(t_cur + h / 5.0, tmp, k[1]);

        // k3
        for (0..dim) |j| tmp[j] = y_cur[j] + h * (a3[0] * k[0][j] + a3[1] * k[1][j]);
        f(t_cur + 3.0 * h / 10.0, tmp, k[2]);

        // k4
        for (0..dim) |j| tmp[j] = y_cur[j] + h * (a4[0] * k[0][j] + a4[1] * k[1][j] + a4[2] * k[2][j]);
        f(t_cur + 4.0 * h / 5.0, tmp, k[3]);

        // k5
        for (0..dim) |j| tmp[j] = y_cur[j] + h * (a5[0] * k[0][j] + a5[1] * k[1][j] + a5[2] * k[2][j] + a5[3] * k[3][j]);
        f(t_cur + 8.0 * h / 9.0, tmp, k[4]);

        // k6
        for (0..dim) |j| tmp[j] = y_cur[j] + h * (a6[0] * k[0][j] + a6[1] * k[1][j] + a6[2] * k[2][j] + a6[3] * k[3][j] + a6[4] * k[4][j]);
        f(t_cur + h, tmp, k[5]);

        // 5th-order solution
        for (0..dim) |j| {
            tmp[j] = y_cur[j] + h * (b5[0] * k[0][j] + b5[1] * k[1][j] + b5[2] * k[2][j] + b5[3] * k[3][j] + b5[4] * k[4][j] + b5[5] * k[5][j]);
        }

        // k7 (for error estimate)
        f(t_cur + h, tmp, k[6]);

        // Error estimate
        var err_norm: f64 = 0.0;
        for (0..dim) |j| {
            const err_j = h * (e[0] * k[0][j] + e[1] * k[1][j] + e[2] * k[2][j] + e[3] * k[3][j] + e[4] * k[4][j] + e[5] * k[5][j] + e[6] * k[6][j]);
            err_norm += err_j * err_j;
        }
        err_norm = @sqrt(err_norm / @as(f64, @floatFromInt(dim)));

        if (err_norm <= tol or h <= h_min) {
            // Accept step
            t_cur += h;
            copySlice(y_cur, tmp);

            const y_store = try allocator.alloc(f64, dim);
            copySlice(y_store, y_cur);
            try t_list.append(t_cur);
            try y_list.append(y_store);
        }

        // Adjust step size
        if (err_norm > 0.0) {
            const factor = 0.9 * math.pow(f64, tol / err_norm, 0.2);
            h *= @min(5.0, @max(0.1, factor));
        } else {
            h *= 2.0;
        }
        h = @min(h_max, @max(h_min, h));
    }

    const t_out = try t_list.toOwnedSlice();
    const y_out = try y_list.toOwnedSlice();

    return OdeResult{ .t = t_out, .y = y_out, .allocator = allocator };
}

// ---------------------------------------------------------------------------
// 4. Explicit midpoint method
// ---------------------------------------------------------------------------

pub fn midpoint(f: OdeFn, y0: []const f64, t_span: [2]f64, dt: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;
    const n_steps = @as(usize, @intFromFloat(@ceil((t_span[1] - t_span[0]) / dt))) + 1;

    var mem = try allocSteps(allocator, n_steps, dim);
    mem.t[0] = t_span[0];
    copySlice(mem.y[0], y0);

    const k1 = try allocator.alloc(f64, dim);
    defer allocator.free(k1);
    const tmp = try allocator.alloc(f64, dim);
    defer allocator.free(tmp);
    const k2 = try allocator.alloc(f64, dim);
    defer allocator.free(k2);

    var i: usize = 1;
    while (i < n_steps) : (i += 1) {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);
        const yc = mem.y[i - 1];

        f(t_cur, yc, k1);
        axpy(tmp, yc, 0.5 * h, k1);
        f(t_cur + 0.5 * h, tmp, k2);
        axpy(mem.y[i], yc, h, k2);

        mem.t[i] = t_cur + h;
    }

    return OdeResult{ .t = mem.t, .y = mem.y, .allocator = allocator };
}

// ---------------------------------------------------------------------------
// 5. Heun's method (improved Euler)
// ---------------------------------------------------------------------------

pub fn heun(f: OdeFn, y0: []const f64, t_span: [2]f64, dt: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;
    const n_steps = @as(usize, @intFromFloat(@ceil((t_span[1] - t_span[0]) / dt))) + 1;

    var mem = try allocSteps(allocator, n_steps, dim);
    mem.t[0] = t_span[0];
    copySlice(mem.y[0], y0);

    const k1 = try allocator.alloc(f64, dim);
    defer allocator.free(k1);
    const k2 = try allocator.alloc(f64, dim);
    defer allocator.free(k2);
    const tmp = try allocator.alloc(f64, dim);
    defer allocator.free(tmp);

    var i: usize = 1;
    while (i < n_steps) : (i += 1) {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);
        const yc = mem.y[i - 1];

        f(t_cur, yc, k1);
        axpy(tmp, yc, h, k1);
        f(t_cur + h, tmp, k2);

        for (mem.y[i], yc, k1, k2) |*yn, yci, k1i, k2i| {
            yn.* = yci + 0.5 * h * (k1i + k2i);
        }
        mem.t[i] = t_cur + h;
    }

    return OdeResult{ .t = mem.t, .y = mem.y, .allocator = allocator };
}

// ---------------------------------------------------------------------------
// 6. 4-step Adams-Bashforth (explicit multistep)
// ---------------------------------------------------------------------------

pub fn adams_bashforth4(f: OdeFn, y0: []const f64, t_span: [2]f64, dt: f64, allocator: Allocator) !OdeResult {
    const dim = y0.len;
    const n_steps = @as(usize, @intFromFloat(@ceil((t_span[1] - t_span[0]) / dt))) + 1;

    if (n_steps < 5) {
        // Fall back to RK4 if too few steps
        return rk4(f, y0, t_span, dt, allocator);
    }

    var mem = try allocSteps(allocator, n_steps, dim);
    mem.t[0] = t_span[0];
    copySlice(mem.y[0], y0);

    // Bootstrap first 3 steps with RK4
    const k1 = try allocator.alloc(f64, dim);
    defer allocator.free(k1);
    const k2 = try allocator.alloc(f64, dim);
    defer allocator.free(k2);
    const k3 = try allocator.alloc(f64, dim);
    defer allocator.free(k3);
    const k4 = try allocator.alloc(f64, dim);
    defer allocator.free(k4);
    const tmp = try allocator.alloc(f64, dim);
    defer allocator.free(tmp);

    // Store f evaluations at each step in a ring buffer of 4
    var fn_hist: [4][]f64 = undefined;
    var fn_alloc_count: usize = 0;
    defer for (fn_hist[0..fn_alloc_count]) |fh| allocator.free(fh);
    for (&fn_hist) |*fh| {
        fh.* = try allocator.alloc(f64, dim);
        fn_alloc_count += 1;
    }

    // RK4 bootstrap for steps 1..3
    f(mem.t[0], mem.y[0], fn_hist[0]);

    for (1..4) |i| {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);
        const yc = mem.y[i - 1];

        f(t_cur, yc, k1);
        axpy(tmp, yc, 0.5 * h, k1);
        f(t_cur + 0.5 * h, tmp, k2);
        axpy(tmp, yc, 0.5 * h, k2);
        f(t_cur + 0.5 * h, tmp, k3);
        axpy(tmp, yc, h, k3);
        f(t_cur + h, tmp, k4);

        for (mem.y[i], yc, k1, k2, k3, k4) |*yn, yci, k1i, k2i, k3i, k4i| {
            yn.* = yci + (h / 6.0) * (k1i + 2.0 * k2i + 2.0 * k3i + k4i);
        }
        mem.t[i] = t_cur + h;
        f(mem.t[i], mem.y[i], fn_hist[i]);
    }

    // Adams-Bashforth 4-step: y_{n+1} = y_n + h/24 * (55*f_n - 59*f_{n-1} + 37*f_{n-2} - 9*f_{n-3})
    var i: usize = 4;
    while (i < n_steps) : (i += 1) {
        const t_cur = mem.t[i - 1];
        const h = @min(dt, t_span[1] - t_cur);

        const f0 = fn_hist[(i - 1) % 4]; // f_n
        const f1 = fn_hist[(i - 2) % 4]; // f_{n-1}
        const f2 = fn_hist[(i - 3) % 4]; // f_{n-2}
        const f3 = fn_hist[(i - 4) % 4]; // f_{n-3}

        for (0..dim) |j| {
            mem.y[i][j] = mem.y[i - 1][j] + (h / 24.0) * (55.0 * f0[j] - 59.0 * f1[j] + 37.0 * f2[j] - 9.0 * f3[j]);
        }
        mem.t[i] = t_cur + h;

        // Evaluate f at the new point and store in ring buffer
        f(mem.t[i], mem.y[i], fn_hist[i % 4]);
    }

    return OdeResult{ .t = mem.t, .y = mem.y, .allocator = allocator };
}

// ===========================================================================
// C-ABI exports
// ===========================================================================

const CodFn = *const fn (f64, [*]const f64, [*]f64, usize) callconv(.C) void;

fn wrapCOde(comptime solver: anytype) type {
    return struct {
        var c_fn: CodFn = undefined;
        var c_dim: usize = 0;

        fn call(t: f64, y: []const f64, dydt: []f64) void {
            c_fn(t, y.ptr, dydt.ptr, c_dim);
        }

        export fn solve(
            func: CodFn,
            y0_ptr: [*]const f64,
            dim: usize,
            t0: f64,
            t1: f64,
            dt_or_tol: f64,
            out_n: *usize,
        ) ?[*]f64 {
            c_fn = func;
            c_dim = dim;
            const y0 = y0_ptr[0..dim];
            const alloc = std.heap.page_allocator;
            var result = solver(&call, y0, .{ t0, t1 }, dt_or_tol, alloc) catch return null;
            out_n.* = result.t.len;
            // Caller is responsible for freeing; we leak intentionally for C interop
            _ = &result;
            return result.t.ptr;
        }
    };
}

comptime {
    _ = wrapCOde(euler);
    _ = wrapCOde(rk4);
    _ = wrapCOde(midpoint);
    _ = wrapCOde(heun);
}

// ===========================================================================
// Tests
// ===========================================================================

// dy/dt = -y, y(0) = 1  =>  y(t) = exp(-t)
fn decayOde(_: f64, y: []const f64, dydt: []f64) void {
    for (dydt, y) |*d, yi| {
        d.* = -yi;
    }
}

fn checkDecaySolution(result: *OdeResult, rel_tol: f64) !void {
    for (result.t, result.y) |ti, yi| {
        const exact = @exp(-ti);
        const err = @abs(yi[0] - exact);
        const scale = @max(1.0, @abs(exact));
        try testing.expect(err / scale < rel_tol);
    }
}

test "euler solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try euler(&decayOde, &y0, .{ 0.0, 1.0 }, 0.001, alloc);
    defer result.deinit();
    // Euler is first-order, so use a loose tolerance
    try checkDecaySolution(&result, 0.01);
}

test "rk4 solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try rk4(&decayOde, &y0, .{ 0.0, 2.0 }, 0.01, alloc);
    defer result.deinit();
    try checkDecaySolution(&result, 1e-8);
}

test "rk45 adaptive solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try rk45(&decayOde, &y0, .{ 0.0, 2.0 }, 1e-8, alloc);
    defer result.deinit();
    // Check final value
    const n = result.t.len;
    const y_final = result.y[n - 1][0];
    const exact = @exp(-result.t[n - 1]);
    try testing.expectApproxEqAbs(exact, y_final, 1e-5);
}

test "midpoint solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try midpoint(&decayOde, &y0, .{ 0.0, 1.0 }, 0.01, alloc);
    defer result.deinit();
    try checkDecaySolution(&result, 1e-4);
}

test "heun solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try heun(&decayOde, &y0, .{ 0.0, 1.0 }, 0.01, alloc);
    defer result.deinit();
    try checkDecaySolution(&result, 1e-4);
}

test "adams_bashforth4 solves dy/dt = -y" {
    const alloc = testing.allocator;
    const y0 = [_]f64{1.0};
    var result = try adams_bashforth4(&decayOde, &y0, .{ 0.0, 2.0 }, 0.01, alloc);
    defer result.deinit();
    try checkDecaySolution(&result, 1e-5);
}

// 2D system: harmonic oscillator  y' = v, v' = -y  =>  y(t) = sin(t), v(t) = cos(t) with y(0)=0, v(0)=1
fn harmonicOde(_: f64, y: []const f64, dydt: []f64) void {
    dydt[0] = y[1]; // dy/dt = v
    dydt[1] = -y[0]; // dv/dt = -y
}

test "rk4 solves 2D harmonic oscillator" {
    const alloc = testing.allocator;
    const y0 = [_]f64{ 0.0, 1.0 };
    var result = try rk4(&harmonicOde, &y0, .{ 0.0, 6.28 }, 0.01, alloc);
    defer result.deinit();

    const n = result.t.len;
    const t_final = result.t[n - 1];
    const y_final = result.y[n - 1][0];
    const v_final = result.y[n - 1][1];

    try testing.expectApproxEqAbs(@sin(t_final), y_final, 1e-6);
    try testing.expectApproxEqAbs(@cos(t_final), v_final, 1e-6);
}
