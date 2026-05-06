const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Robust Control — H-infinity norm approximation
// ═══════════════════════════════════════════════════════════════════

pub fn hInfinityNorm(G_mag: []const f64, freqs: usize) f64 {
    var max_gain: f64 = 0;
    for (0..freqs) |i| {
        if (G_mag[i] > max_gain) max_gain = G_mag[i];
    }
    return max_gain;
}

// ═══════════════════════════════════════════════════════════════════
// Model Predictive Control (MPC) — simplified linear
// ═══════════════════════════════════════════════════════════════════

pub const MPCConfig = struct {
    horizon: usize,
    dt: f64,
    q_weight: f64, // state cost
    r_weight: f64, // control cost
    u_min: f64,
    u_max: f64,
};

pub fn mpcSolve(
    A: [4]f64, // 2x2 state matrix
    B: [2]f64, // 2x1 input matrix
    x: [2]f64, // current state
    x_ref: [2]f64, // reference
    config: MPCConfig,
) f64 {
    // Simple gradient descent on control sequence
    var u_seq: [20]f64 = [_]f64{0} ** 20;
    const N = @min(config.horizon, 20);

    for (0..50) |_| { // optimization iterations
        // Compute cost gradient numerically
        for (0..N) |k| {
            const eps: f64 = 0.01;
            const cost_plus = mpcCost(A, B, x, x_ref, u_seq, N, k, eps, config);
            const cost_minus = mpcCost(A, B, x, x_ref, u_seq, N, k, -eps, config);
            const grad = (cost_plus - cost_minus) / (2.0 * eps);
            u_seq[k] -= 0.1 * grad;
            u_seq[k] = @max(config.u_min, @min(config.u_max, u_seq[k]));
        }
    }
    return u_seq[0];
}

fn mpcCost(A: [4]f64, B: [2]f64, x0: [2]f64, x_ref: [2]f64, u_seq: [20]f64, N: usize, perturb_idx: usize, perturb_val: f64, config: MPCConfig) f64 {
    var state = x0;
    var cost: f64 = 0;

    for (0..N) |k| {
        var u = u_seq[k];
        if (k == perturb_idx) u += perturb_val;

        // State cost
        const ex = state[0] - x_ref[0];
        const ey = state[1] - x_ref[1];
        cost += config.q_weight * (ex * ex + ey * ey);
        cost += config.r_weight * u * u;

        // State update: x_next = A*x + B*u
        const x0_new = A[0] * state[0] + A[1] * state[1] + B[0] * u;
        const x1_new = A[2] * state[0] + A[3] * state[1] + B[1] * u;
        state = .{ x0_new, x1_new };
    }
    return cost;
}

// ═══════════════════════════════════════════════════════════════════
// Kalman Filter
// ═══════════════════════════════════════════════════════════════════

pub const KalmanFilter1D = struct {
    x: f64, // state estimate
    p: f64, // error covariance
    q: f64, // process noise
    r: f64, // measurement noise
    a: f64, // state transition
    h: f64, // observation model

    pub fn predict(self: *KalmanFilter1D) void {
        self.x = self.a * self.x;
        self.p = self.a * self.p * self.a + self.q;
    }

    pub fn update(self: *KalmanFilter1D, z: f64) void {
        const y = z - self.h * self.x; // innovation
        const s = self.h * self.p * self.h + self.r; // innovation covariance
        const k = self.p * self.h / s; // Kalman gain
        self.x += k * y;
        self.p = (1.0 - k * self.h) * self.p;
    }
};

// ═══════════════════════════════════════════════════════════════════
// LQR — Linear Quadratic Regulator (2D)
// ═══════════════════════════════════════════════════════════════════

pub fn lqrGain2D(
    A: [4]f64,
    B: [2]f64,
    Q: [4]f64,
    R: f64,
    max_iter: usize,
) [2]f64 {
    // Solve discrete Riccati equation iteratively
    var P = Q;

    for (0..max_iter) |_| {
        // K = (R + B'PB)^-1 * B'PA
        const bpb = B[0] * (P[0] * B[0] + P[1] * B[1]) + B[1] * (P[2] * B[0] + P[3] * B[1]);
        const inv_rbpb = 1.0 / (R + bpb);

        const bpa0 = B[0] * (P[0] * A[0] + P[1] * A[2]) + B[1] * (P[2] * A[0] + P[3] * A[2]);
        const bpa1 = B[0] * (P[0] * A[1] + P[1] * A[3]) + B[1] * (P[2] * A[1] + P[3] * A[3]);

        const k0 = inv_rbpb * bpa0;
        const k1 = inv_rbpb * bpa1;

        // P_new = Q + A'PA - A'PB*K
        const apa00 = A[0] * (P[0] * A[0] + P[1] * A[2]) + A[2] * (P[2] * A[0] + P[3] * A[2]);
        const apa01 = A[0] * (P[0] * A[1] + P[1] * A[3]) + A[2] * (P[2] * A[1] + P[3] * A[3]);
        const apa10 = A[1] * (P[0] * A[0] + P[1] * A[2]) + A[3] * (P[2] * A[0] + P[3] * A[2]);
        const apa11 = A[1] * (P[0] * A[1] + P[1] * A[3]) + A[3] * (P[2] * A[1] + P[3] * A[3]);

        const apbk00 = (A[0] * (P[0] * B[0] + P[1] * B[1]) + A[2] * (P[2] * B[0] + P[3] * B[1])) * k0;
        const apbk01 = (A[0] * (P[0] * B[0] + P[1] * B[1]) + A[2] * (P[2] * B[0] + P[3] * B[1])) * k1;
        const apbk10 = (A[1] * (P[0] * B[0] + P[1] * B[1]) + A[3] * (P[2] * B[0] + P[3] * B[1])) * k0;
        const apbk11 = (A[1] * (P[0] * B[0] + P[1] * B[1]) + A[3] * (P[2] * B[0] + P[3] * B[1])) * k1;

        P[0] = Q[0] + apa00 - apbk00;
        P[1] = Q[1] + apa01 - apbk01;
        P[2] = Q[2] + apa10 - apbk10;
        P[3] = Q[3] + apa11 - apbk11;
    }

    // Final K
    const bpb = B[0] * (P[0] * B[0] + P[1] * B[1]) + B[1] * (P[2] * B[0] + P[3] * B[1]);
    const inv_rbpb = 1.0 / (R + bpb);
    const bpa0 = B[0] * (P[0] * A[0] + P[1] * A[2]) + B[1] * (P[2] * A[0] + P[3] * A[2]);
    const bpa1 = B[0] * (P[0] * A[1] + P[1] * A[3]) + B[1] * (P[2] * A[1] + P[3] * A[3]);

    return .{ inv_rbpb * bpa0, inv_rbpb * bpa1 };
}

// ═══════════════════════════════════════════════════════════════════
// PID Controller
// ═══════════════════════════════════════════════════════════════════

pub const PIDController = struct {
    kp: f64,
    ki: f64,
    kd: f64,
    integral: f64 = 0,
    prev_error: f64 = 0,
    output_min: f64 = -math.inf(f64),
    output_max: f64 = math.inf(f64),

    pub fn compute(self: *PIDController, setpoint: f64, measurement: f64, dt: f64) f64 {
        const error_val = setpoint - measurement;
        self.integral += error_val * dt;
        const derivative = if (dt > 0) (error_val - self.prev_error) / dt else 0;
        self.prev_error = error_val;

        var output = self.kp * error_val + self.ki * self.integral + self.kd * derivative;
        output = @max(self.output_min, @min(self.output_max, output));

        // Anti-windup
        if (output == self.output_max or output == self.output_min) {
            self.integral -= error_val * dt;
        }
        return output;
    }
};

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "kalman filter 1D" {
    var kf = KalmanFilter1D{ .x = 0, .p = 1, .q = 0.01, .r = 0.1, .a = 1, .h = 1 };
    // Feed constant measurements
    for (0..20) |_| {
        kf.predict();
        kf.update(5.0);
    }
    try testing.expectApproxEqAbs(kf.x, 5.0, 0.5);
}

test "pid controller" {
    var pid = PIDController{ .kp = 1.0, .ki = 0.1, .kd = 0.01 };
    var measurement: f64 = 0;
    for (0..100) |_| {
        const u = pid.compute(10.0, measurement, 0.1);
        measurement += u * 0.1; // simple plant
    }
    try testing.expect(@abs(measurement - 10.0) < 2.0);
}

test "lqr gain" {
    const A = [4]f64{ 1, 0.1, 0, 1 }; // double integrator
    const B = [2]f64{ 0.005, 0.1 };
    const Q = [4]f64{ 1, 0, 0, 1 };
    const K = lqrGain2D(A, B, Q, 1.0, 100);
    try testing.expect(K[0] > 0);
    try testing.expect(K[1] > 0);
}

test "mpc solve" {
    const A = [4]f64{ 1, 0.1, 0, 1 };
    const B = [2]f64{ 0.005, 0.1 };
    const x = [2]f64{ 1.0, 0.0 };
    const x_ref = [2]f64{ 0.0, 0.0 };
    const config = MPCConfig{ .horizon = 10, .dt = 0.1, .q_weight = 1.0, .r_weight = 0.1, .u_min = -10, .u_max = 10 };
    const u = mpcSolve(A, B, x, x_ref, config);
    try testing.expect(u < 0); // should push state toward zero
}

test "h infinity norm" {
    const gains = [_]f64{ 1.0, 2.0, 5.0, 3.0, 1.0 };
    try testing.expectApproxEqAbs(hInfinityNorm(&gains, 5), 5.0, 1e-10);
}
