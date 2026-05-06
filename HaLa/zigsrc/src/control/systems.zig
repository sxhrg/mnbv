const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;
const testing = std.testing;

// ---------------------------------------------------------------------------
// State-space representation:  dx/dt = Ax + Bu,  y = Cx + Du
// Matrices stored row-major as flat slices.
// ---------------------------------------------------------------------------
pub const StateSpace = struct {
    A: []f64, // n x n
    B: []f64, // n x m
    C: []f64, // p x n
    D: []f64, // p x m
    n: u32, // state dimension
    m: u32, // input dimension
    p: u32, // output dimension
    allocator: Allocator,

    pub fn init(allocator: Allocator, n: u32, m: u32, p: u32) !StateSpace {
        const a = try allocator.alloc(f64, @as(usize, n) * @as(usize, n));
        errdefer allocator.free(a);
        const b = try allocator.alloc(f64, @as(usize, n) * @as(usize, m));
        errdefer allocator.free(b);
        const c = try allocator.alloc(f64, @as(usize, p) * @as(usize, n));
        errdefer allocator.free(c);
        const d = try allocator.alloc(f64, @as(usize, p) * @as(usize, m));
        errdefer allocator.free(d);

        @memset(a, 0.0);
        @memset(b, 0.0);
        @memset(c, 0.0);
        @memset(d, 0.0);

        return StateSpace{
            .A = a,
            .B = b,
            .C = c,
            .D = d,
            .n = n,
            .m = m,
            .p = p,
            .allocator = allocator,
        };
    }

    pub fn deinit(self: *StateSpace) void {
        self.allocator.free(self.A);
        self.allocator.free(self.B);
        self.allocator.free(self.C);
        self.allocator.free(self.D);
    }
};

// ---------------------------------------------------------------------------
// Matrix-vector helpers (row-major)
// ---------------------------------------------------------------------------
fn matVecMul(mat: []const f64, cols: usize, vec: []const f64, out: []f64) void {
    const rows = out.len;
    for (0..rows) |i| {
        var s: f64 = 0.0;
        for (0..cols) |j| {
            s += mat[i * cols + j] * vec[j];
        }
        out[i] = s;
    }
}

fn vecAdd(a: []const f64, b: []const f64, out: []f64) void {
    for (0..a.len) |i| {
        out[i] = a[i] + b[i];
    }
}

fn vecScale(a: []const f64, s: f64, out: []f64) void {
    for (0..a.len) |i| {
        out[i] = a[i] * s;
    }
}

fn vecAddScaled(base: []const f64, delta: []const f64, s: f64, out: []f64) void {
    for (0..base.len) |i| {
        out[i] = base[i] + delta[i] * s;
    }
}

// ---------------------------------------------------------------------------
// RK4 state-space simulation
// Returns array of output vectors (p values) at each time step.
// u: input matrix  (num_steps x m), row-major
// t: time vector   (num_steps)
// x0: initial state (n)
// ---------------------------------------------------------------------------
pub fn simulate(
    sys: *const StateSpace,
    u: []const f64,
    t: []const f64,
    x0: []const f64,
    allocator: Allocator,
) ![]f64 {
    const n: usize = sys.n;
    const m: usize = sys.m;
    const p: usize = sys.p;
    const num_steps = t.len;

    // output buffer: num_steps * p
    const y_out = try allocator.alloc(f64, num_steps * p);
    errdefer allocator.free(y_out);

    // working vectors
    var x = try allocator.alloc(f64, n);
    defer allocator.free(x);
    var x_tmp = try allocator.alloc(f64, n);
    defer allocator.free(x_tmp);
    var k1 = try allocator.alloc(f64, n);
    defer allocator.free(k1);
    var k2 = try allocator.alloc(f64, n);
    defer allocator.free(k2);
    var k3 = try allocator.alloc(f64, n);
    defer allocator.free(k3);
    var k4 = try allocator.alloc(f64, n);
    defer allocator.free(k4);
    var ax = try allocator.alloc(f64, n);
    defer allocator.free(ax);
    var bu = try allocator.alloc(f64, n);
    defer allocator.free(bu);
    var cx = try allocator.alloc(f64, p);
    defer allocator.free(cx);
    var du = try allocator.alloc(f64, p);
    defer allocator.free(du);

    @memcpy(x, x0);

    for (0..num_steps) |i| {
        const ui = u[i * m .. i * m + m];

        // output y = Cx + Du
        matVecMul(sys.C, n, x, cx);
        matVecMul(sys.D, m, ui, du);
        vecAdd(cx, du, y_out[i * p .. i * p + p]);

        if (i + 1 < num_steps) {
            const dt = t[i + 1] - t[i];

            // dx/dt = Ax + Bu  (derivative helper)
            const derivFn = struct {
                fn f(
                    sys_inner: *const StateSpace,
                    state: []const f64,
                    input: []const f64,
                    ax_buf: []f64,
                    bu_buf: []f64,
                    out: []f64,
                ) void {
                    matVecMul(sys_inner.A, sys_inner.n, state, ax_buf);
                    matVecMul(sys_inner.B, sys_inner.m, input, bu_buf);
                    vecAdd(ax_buf, bu_buf, out);
                }
            }.f;

            // k1
            derivFn(sys, x, ui, ax, bu, k1);
            // k2
            vecAddScaled(x, k1, dt * 0.5, x_tmp);
            derivFn(sys, x_tmp, ui, ax, bu, k2);
            // k3
            vecAddScaled(x, k2, dt * 0.5, x_tmp);
            derivFn(sys, x_tmp, ui, ax, bu, k3);
            // k4
            vecAddScaled(x, k3, dt, x_tmp);
            derivFn(sys, x_tmp, ui, ax, bu, k4);

            // x += dt/6 * (k1 + 2*k2 + 2*k3 + k4)
            for (0..n) |j| {
                x[j] += dt / 6.0 * (k1[j] + 2.0 * k2[j] + 2.0 * k3[j] + k4[j]);
            }
        }
    }

    return y_out;
}

// ---------------------------------------------------------------------------
// Unit step response
// ---------------------------------------------------------------------------
pub fn stepResponse(
    sys: *const StateSpace,
    t_final: f64,
    dt: f64,
    allocator: Allocator,
) !struct { t: []f64, y: []f64, num_steps: usize } {
    const num_steps: usize = @intFromFloat(@ceil(t_final / dt)) + 1;
    const m: usize = sys.m;
    const p: usize = sys.p;
    const n: usize = sys.n;

    var t = try allocator.alloc(f64, num_steps);
    errdefer allocator.free(t);
    var u = try allocator.alloc(f64, num_steps * m);
    errdefer allocator.free(u);
    var x0 = try allocator.alloc(f64, n);
    defer allocator.free(x0);

    for (0..num_steps) |i| {
        t[i] = @as(f64, @floatFromInt(i)) * dt;
    }
    // unit step on all inputs
    @memset(u, 1.0);
    @memset(x0, 0.0);

    const y = try simulate(sys, u, t, x0, allocator);
    allocator.free(u);

    return .{ .t = t, .y = y, .num_steps = num_steps };
}

// ---------------------------------------------------------------------------
// Unit impulse response (approximate: pulse of height 1/dt for first step)
// ---------------------------------------------------------------------------
pub fn impulseResponse(
    sys: *const StateSpace,
    t_final: f64,
    dt: f64,
    allocator: Allocator,
) !struct { t: []f64, y: []f64, num_steps: usize } {
    const num_steps: usize = @intFromFloat(@ceil(t_final / dt)) + 1;
    const m: usize = sys.m;
    const p: usize = sys.p;
    const n: usize = sys.n;

    var t = try allocator.alloc(f64, num_steps);
    errdefer allocator.free(t);
    var u = try allocator.alloc(f64, num_steps * m);
    errdefer allocator.free(u);
    var x0 = try allocator.alloc(f64, n);
    defer allocator.free(x0);

    for (0..num_steps) |i| {
        t[i] = @as(f64, @floatFromInt(i)) * dt;
    }
    @memset(u, 0.0);
    // impulse: 1/dt for the first time step
    for (0..m) |j| {
        u[j] = 1.0 / dt;
    }
    @memset(x0, 0.0);

    const y = try simulate(sys, u, t, x0, allocator);
    allocator.free(u);

    return .{ .t = t, .y = y, .num_steps = num_steps };
}

// ---------------------------------------------------------------------------
// Transfer function  H(s) = num(s) / den(s)
// Coefficients in descending power order: [b_n, b_{n-1}, ..., b_0]
// ---------------------------------------------------------------------------
pub const TransferFunction = struct {
    num: []f64,
    den: []f64,
    allocator: Allocator,

    pub fn init(allocator: Allocator, num: []const f64, den: []const f64) !TransferFunction {
        const n = try allocator.alloc(f64, num.len);
        errdefer allocator.free(n);
        const d = try allocator.alloc(f64, den.len);
        errdefer allocator.free(d);
        @memcpy(n, num);
        @memcpy(d, den);
        return TransferFunction{ .num = n, .den = d, .allocator = allocator };
    }

    pub fn deinit(self: *TransferFunction) void {
        self.allocator.free(self.num);
        self.allocator.free(self.den);
    }
};

// ---------------------------------------------------------------------------
// Evaluate transfer function at complex point s = s_re + j*s_im
// Returns (real, imag) of H(s).
// ---------------------------------------------------------------------------
pub fn evalTF(tf: *const TransferFunction, s_re: f64, s_im: f64) struct { re: f64, im: f64 } {
    // Evaluate polynomial using Horner's method in complex arithmetic
    const polyEval = struct {
        fn f(coeffs: []const f64, re: f64, im: f64) struct { re: f64, im: f64 } {
            var acc_re: f64 = 0.0;
            var acc_im: f64 = 0.0;
            for (coeffs) |c| {
                // acc = acc * s + c
                const new_re = acc_re * re - acc_im * im + c;
                const new_im = acc_re * im + acc_im * re;
                acc_re = new_re;
                acc_im = new_im;
            }
            return .{ .re = acc_re, .im = acc_im };
        }
    }.f;

    const num = polyEval(tf.num, s_re, s_im);
    const den = polyEval(tf.den, s_re, s_im);

    // complex division: num / den
    const denom = den.re * den.re + den.im * den.im;
    if (denom == 0.0) {
        return .{ .re = math.inf(f64), .im = math.inf(f64) };
    }
    return .{
        .re = (num.re * den.re + num.im * den.im) / denom,
        .im = (num.im * den.re - num.re * den.im) / denom,
    };
}

// ---------------------------------------------------------------------------
// Transfer function -> State-space (controllable canonical form)
// Assumes den[0] != 0 (monic after normalization). SISO only.
// ---------------------------------------------------------------------------
pub fn tf2ss(tf: *const TransferFunction, allocator: Allocator) !StateSpace {
    const den_len = tf.den.len;
    const num_len = tf.num.len;
    if (den_len < 2) return error.InvalidDenominator;

    const n: u32 = @intCast(den_len - 1);
    const nu: usize = n;

    var sys = try StateSpace.init(allocator, n, 1, 1);
    errdefer sys.deinit();

    // Normalize by den[0]
    const a0 = tf.den[0];

    // A matrix: companion form
    // Row i (0..n-2): A[i][i+1] = 1
    // Last row: -a_{n}, -a_{n-1}, ..., -a_1  (normalized)
    for (0..nu) |i| {
        if (i + 1 < nu) {
            sys.A[i * nu + (i + 1)] = 1.0;
        }
    }
    for (0..nu) |j| {
        sys.A[(nu - 1) * nu + j] = -tf.den[den_len - 1 - j] / a0;
    }

    // B matrix: [0, 0, ..., 1]^T
    sys.B[nu - 1] = 1.0;

    // C matrix: numerator coefficients (padded with leading zeros if needed)
    // We need to express num in terms of the state.
    // For controllable canonical form with proper TF:
    // C = [b_n, b_{n-1}, ..., b_1] - d * [a_n, ..., a_1]  (normalized)
    // D = b_0 / a_0  (if num and den same length)
    if (num_len >= den_len) {
        // D feed-through
        sys.D[0] = tf.num[0] / a0;
        for (0..nu) |j| {
            const b_val: f64 = if (j + 1 < num_len) tf.num[j + 1] / a0 else 0.0;
            const a_val: f64 = tf.den[j + 1] / a0;
            sys.C[nu - 1 - j] = b_val - sys.D[0] * a_val;
        }
    } else {
        // strictly proper: D = 0
        sys.D[0] = 0.0;
        for (0..nu) |j| {
            const idx = den_len - 1 - j; // maps to coefficient index from the end
            if (idx < num_len) {
                sys.C[j] = tf.num[num_len - 1 - (nu - 1 - j)] / a0;
            } else {
                // pad index calculation
                const rev_j = nu - 1 - j;
                if (rev_j < num_len) {
                    sys.C[j] = tf.num[rev_j] / a0;
                } else {
                    sys.C[j] = 0.0;
                }
            }
        }
        // Simpler approach: pad numerator to length n, place in C reversed
        @memset(sys.C, 0.0);
        const offset = nu - num_len;
        for (0..num_len) |i| {
            sys.C[nu - 1 - (offset + i)] = tf.num[i] / a0;
        }
    }

    return sys;
}

// ---------------------------------------------------------------------------
// PID Controller
// ---------------------------------------------------------------------------
pub const PID = struct {
    kp: f64,
    ki: f64,
    kd: f64,
    integral: f64,
    prev_error: f64,

    pub fn init(kp: f64, ki: f64, kd: f64) PID {
        return PID{
            .kp = kp,
            .ki = ki,
            .kd = kd,
            .integral = 0.0,
            .prev_error = 0.0,
        };
    }

    pub fn update(self: *PID, err: f64, dt: f64) f64 {
        self.integral += err * dt;
        const derivative = if (dt > 0.0) (err - self.prev_error) / dt else 0.0;
        self.prev_error = err;
        return self.kp * err + self.ki * self.integral + self.kd * derivative;
    }

    pub fn reset(self: *PID) void {
        self.integral = 0.0;
        self.prev_error = 0.0;
    }
};

// ---------------------------------------------------------------------------
// Bode plot data: magnitude (dB) and phase (degrees) vs frequency
// freqs: array of angular frequencies (rad/s)
// ---------------------------------------------------------------------------
pub fn bode(
    tf: *const TransferFunction,
    freqs: []const f64,
    mag_out: []f64,
    phase_out: []f64,
) void {
    for (freqs, 0..) |w, i| {
        const h = evalTF(tf, 0.0, w);
        const magnitude = @sqrt(h.re * h.re + h.im * h.im);
        mag_out[i] = 20.0 * @log10(magnitude);
        phase_out[i] = math.atan2(h.im, h.re) * (180.0 / math.pi);
    }
}

// ---------------------------------------------------------------------------
// Nyquist plot data: real and imaginary parts of H(jw)
// ---------------------------------------------------------------------------
pub fn nyquist(
    tf: *const TransferFunction,
    freqs: []const f64,
    re_out: []f64,
    im_out: []f64,
) void {
    for (freqs, 0..) |w, i| {
        const h = evalTF(tf, 0.0, w);
        re_out[i] = h.re;
        im_out[i] = h.im;
    }
}

// ===========================================================================
// Tests
// ===========================================================================
test "PID basic" {
    var pid = PID.init(1.0, 0.1, 0.01);

    // Drive error to zero over several steps
    var output: f64 = 0.0;
    const setpoint: f64 = 1.0;
    const dt: f64 = 0.01;

    for (0..1000) |_| {
        const err = setpoint - output;
        const control = pid.update(err, dt);
        // simple first-order plant: output += control * dt
        output += control * dt;
    }

    // Should converge close to setpoint
    try testing.expect(@abs(output - setpoint) < 0.1);
}

test "PID reset" {
    var pid = PID.init(2.0, 0.5, 0.1);
    _ = pid.update(1.0, 0.01);
    _ = pid.update(0.5, 0.01);
    pid.reset();
    try testing.expectEqual(@as(f64, 0.0), pid.integral);
    try testing.expectEqual(@as(f64, 0.0), pid.prev_error);
}

test "step response of first-order system" {
    // G(s) = 1/(s+1)  =>  A=[-1], B=[1], C=[1], D=[0]
    const allocator = testing.allocator;
    var sys = try StateSpace.init(allocator, 1, 1, 1);
    defer sys.deinit();

    sys.A[0] = -1.0;
    sys.B[0] = 1.0;
    sys.C[0] = 1.0;
    sys.D[0] = 0.0;

    var result = try stepResponse(&sys, 10.0, 0.01, allocator);
    defer allocator.free(result.t);
    defer allocator.free(result.y);

    // At t=10, first-order step response should be ~1 - e^{-10} ≈ 0.99995
    const last = result.y[result.num_steps - 1];
    try testing.expect(@abs(last - 1.0) < 0.01);

    // At t≈1 (index 100), should be ~1 - e^{-1} ≈ 0.632
    const at_tau = result.y[100];
    try testing.expect(@abs(at_tau - 0.632) < 0.02);
}

test "bode of integrator" {
    // H(s) = 1/s  =>  num=[1], den=[1, 0]
    const allocator = testing.allocator;
    var tf = try TransferFunction.init(allocator, &[_]f64{1.0}, &[_]f64{ 1.0, 0.0 });
    defer tf.deinit();

    var mag = [_]f64{ 0.0, 0.0, 0.0 };
    var phase = [_]f64{ 0.0, 0.0, 0.0 };
    const freqs = [_]f64{ 0.1, 1.0, 10.0 };

    bode(&tf, &freqs, &mag, &phase);

    // |1/jw| = 1/w  =>  20*log10(1/w)
    // At w=1: mag = 0 dB
    try testing.expect(@abs(mag[1] - 0.0) < 0.01);
    // At w=0.1: mag = 20 dB
    try testing.expect(@abs(mag[0] - 20.0) < 0.01);
    // At w=10: mag = -20 dB
    try testing.expect(@abs(mag[2] - (-20.0)) < 0.01);

    // Phase of 1/(jw) = -90 degrees
    for (phase) |p| {
        try testing.expect(@abs(p - (-90.0)) < 0.1);
    }
}

test "evalTF basic" {
    // H(s) = (s+1)/(s+2)  at s=0 => 1/2 = 0.5
    const allocator = testing.allocator;
    var tf = try TransferFunction.init(allocator, &[_]f64{ 1.0, 1.0 }, &[_]f64{ 1.0, 2.0 });
    defer tf.deinit();

    const h = evalTF(&tf, 0.0, 0.0);
    try testing.expect(@abs(h.re - 0.5) < 1e-10);
    try testing.expect(@abs(h.im) < 1e-10);
}

test "nyquist data" {
    const allocator = testing.allocator;
    var tf = try TransferFunction.init(allocator, &[_]f64{1.0}, &[_]f64{ 1.0, 1.0 });
    defer tf.deinit();

    var re = [_]f64{ 0.0, 0.0 };
    var im = [_]f64{ 0.0, 0.0 };
    const freqs = [_]f64{ 0.0, 1.0 };

    nyquist(&tf, &freqs, &re, &im);

    // At w=0: H(0) = 1/1 = 1+0j
    try testing.expect(@abs(re[0] - 1.0) < 1e-10);
    try testing.expect(@abs(im[0]) < 1e-10);

    // At w=1: H(j) = 1/(1+j) = (1-j)/2 = 0.5 - 0.5j
    try testing.expect(@abs(re[1] - 0.5) < 1e-10);
    try testing.expect(@abs(im[1] - (-0.5)) < 1e-10);
}
