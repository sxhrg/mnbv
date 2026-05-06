const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;
const testing = std.testing;

// ---------------------------------------------------------------------------
// 3D Vector helper
// ---------------------------------------------------------------------------
pub const Vec3 = struct {
    x: f64 = 0.0,
    y: f64 = 0.0,
    z: f64 = 0.0,

    pub fn add(a: Vec3, b: Vec3) Vec3 {
        return .{ .x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z };
    }

    pub fn sub(a: Vec3, b: Vec3) Vec3 {
        return .{ .x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z };
    }

    pub fn scale(v: Vec3, s: f64) Vec3 {
        return .{ .x = v.x * s, .y = v.y * s, .z = v.z * s };
    }

    pub fn dot(a: Vec3, b: Vec3) f64 {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    pub fn length(v: Vec3) f64 {
        return @sqrt(v.dot(v));
    }

    pub fn normalize(v: Vec3) Vec3 {
        const len = v.length();
        if (len == 0.0) return v;
        return v.scale(1.0 / len);
    }
};

// ---------------------------------------------------------------------------
// Particle
// ---------------------------------------------------------------------------
pub const Particle = struct {
    pos: Vec3 = .{},
    vel: Vec3 = .{},
    prev_pos: Vec3 = .{}, // for Verlet
    mass: f64 = 1.0,
    force: Vec3 = .{},

    pub fn kineticEnergy(self: *const Particle) f64 {
        return 0.5 * self.mass * self.vel.dot(self.vel);
    }
};

// ---------------------------------------------------------------------------
// Verlet integration (velocity Verlet variant)
// Assumes forces are already computed for current positions.
// After call, forces should be recomputed for new positions.
// ---------------------------------------------------------------------------
pub fn verletIntegrate(particles: []Particle, dt: f64) void {
    for (particles) |*p| {
        const acc = p.force.scale(1.0 / p.mass);

        // Update position: x(t+dt) = x(t) + v(t)*dt + 0.5*a(t)*dt^2
        const new_pos = p.pos.add(p.vel.scale(dt)).add(acc.scale(0.5 * dt * dt));

        // Store old acceleration for velocity update
        // Half-step velocity: v(t+dt/2) = v(t) + 0.5*a(t)*dt
        const vel_half = p.vel.add(acc.scale(0.5 * dt));

        p.prev_pos = p.pos;
        p.pos = new_pos;
        // Velocity will be completed after force recomputation.
        // For a self-contained step, we complete with current acceleration:
        // v(t+dt) = v(t+dt/2) + 0.5*a(t+dt)*dt
        // Since we don't recompute forces here, use same acceleration (symplectic approx)
        p.vel = vel_half.add(acc.scale(0.5 * dt));
    }
}

// ---------------------------------------------------------------------------
// Leapfrog integration
// kick-drift-kick variant
// ---------------------------------------------------------------------------
pub fn leapfrogIntegrate(particles: []Particle, dt: f64) void {
    // Half kick
    for (particles) |*p| {
        const acc = p.force.scale(1.0 / p.mass);
        p.vel = p.vel.add(acc.scale(0.5 * dt));
    }
    // Drift
    for (particles) |*p| {
        p.prev_pos = p.pos;
        p.pos = p.pos.add(p.vel.scale(dt));
    }
    // Forces should be recomputed here for full accuracy.
    // Second half kick (using same forces as approximation for self-contained step)
    for (particles) |*p| {
        const acc = p.force.scale(1.0 / p.mass);
        p.vel = p.vel.add(acc.scale(0.5 * dt));
    }
}

// ---------------------------------------------------------------------------
// Newtonian gravitational force on p1 due to p2
// F = G * m1 * m2 / r^2 * r_hat  (directed from p1 toward p2)
// ---------------------------------------------------------------------------
const G_CONST: f64 = 6.67430e-11;

pub fn gravityForce(p1: *const Particle, p2: *const Particle) Vec3 {
    const r = p2.pos.sub(p1.pos);
    const dist = r.length();
    if (dist < 1e-10) return .{};
    const mag = G_CONST * p1.mass * p2.mass / (dist * dist);
    return r.normalize().scale(mag);
}

// ---------------------------------------------------------------------------
// Hooke's law spring force on p1 due to spring connecting p1-p2
// F = -k * (|r| - rest_length) * r_hat  (restoring)
// Returns force acting on p1.
// ---------------------------------------------------------------------------
pub fn springForce(p1: *const Particle, p2: *const Particle, k: f64, rest_length: f64) Vec3 {
    const r = p2.pos.sub(p1.pos);
    const dist = r.length();
    if (dist < 1e-15) return .{};
    const stretch = dist - rest_length;
    return r.normalize().scale(k * stretch);
}

// ---------------------------------------------------------------------------
// N-body gravity simulation step
// Computes all pairwise gravitational forces, then integrates with Verlet.
// ---------------------------------------------------------------------------
pub fn nbodyStep(particles: []Particle, dt: f64) void {
    // Clear forces
    for (particles) |*p| {
        p.force = .{};
    }

    // Accumulate pairwise gravitational forces
    for (0..particles.len) |i| {
        for (i + 1..particles.len) |j| {
            const f = gravityForce(&particles[i], &particles[j]);
            particles[i].force = particles[i].force.add(f);
            particles[j].force = particles[j].force.sub(f); // Newton's 3rd law
        }
    }

    // Integrate
    verletIntegrate(particles, dt);
}

// ---------------------------------------------------------------------------
// Simple pendulum ODE:  d^2(theta)/dt^2 = -(g/L)*sin(theta)
// Returns (d_theta, d_omega) = (omega, -(g/L)*sin(theta))
// ---------------------------------------------------------------------------
pub fn pendulumODE(theta: f64, omega: f64, g: f64, L: f64) struct { dtheta: f64, domega: f64 } {
    return .{
        .dtheta = omega,
        .domega = -(g / L) * @sin(theta),
    };
}

// ---------------------------------------------------------------------------
// Double pendulum state: [theta1, omega1, theta2, omega2]
// RK4 step using full nonlinear equations of motion.
// ---------------------------------------------------------------------------
pub const DoublePendulumState = struct {
    theta1: f64,
    omega1: f64,
    theta2: f64,
    omega2: f64,
};

fn doublePendulumDerivs(
    s: DoublePendulumState,
    m1: f64,
    m2: f64,
    L1: f64,
    L2: f64,
    g: f64,
) DoublePendulumState {
    const dt1 = s.theta1 - s.theta2;
    const sin_dt = @sin(dt1);
    const cos_dt = @cos(dt1);
    const sin1 = @sin(s.theta1);
    const sin2 = @sin(s.theta2);

    const M = m1 + m2;

    // Denominators
    const den1 = L1 * (M - m2 * cos_dt * cos_dt);
    const den2 = L2 * (M - m2 * cos_dt * cos_dt);

    // Angular accelerations
    const alpha1 = (-m2 * L1 * s.omega1 * s.omega1 * sin_dt * cos_dt +
        m2 * g * sin2 * cos_dt -
        m2 * L2 * s.omega2 * s.omega2 * sin_dt -
        M * g * sin1) / den1;

    const alpha2 = (m2 * L2 * s.omega2 * s.omega2 * sin_dt * cos_dt +
        M * g * sin1 * cos_dt -
        M * L1 * s.omega1 * s.omega1 * sin_dt -
        M * g * sin2) / den2;

    return .{
        .theta1 = s.omega1,
        .omega1 = alpha1,
        .theta2 = s.omega2,
        .omega2 = alpha2,
    };
}

fn dpAdd(a: DoublePendulumState, b: DoublePendulumState) DoublePendulumState {
    return .{
        .theta1 = a.theta1 + b.theta1,
        .omega1 = a.omega1 + b.omega1,
        .theta2 = a.theta2 + b.theta2,
        .omega2 = a.omega2 + b.omega2,
    };
}

fn dpScale(a: DoublePendulumState, s: f64) DoublePendulumState {
    return .{
        .theta1 = a.theta1 * s,
        .omega1 = a.omega1 * s,
        .theta2 = a.theta2 * s,
        .omega2 = a.omega2 * s,
    };
}

pub fn doublePendulumStep(
    state: DoublePendulumState,
    dt: f64,
    m1: f64,
    m2: f64,
    L1: f64,
    L2: f64,
    g: f64,
) DoublePendulumState {
    const k1 = doublePendulumDerivs(state, m1, m2, L1, L2, g);
    const k2 = doublePendulumDerivs(dpAdd(state, dpScale(k1, 0.5 * dt)), m1, m2, L1, L2, g);
    const k3 = doublePendulumDerivs(dpAdd(state, dpScale(k2, 0.5 * dt)), m1, m2, L1, L2, g);
    const k4 = doublePendulumDerivs(dpAdd(state, dpScale(k3, dt)), m1, m2, L1, L2, g);

    return dpAdd(state, dpScale(dpAdd(dpAdd(k1, dpScale(k2, 2.0)), dpAdd(dpScale(k3, 2.0), k4)), dt / 6.0));
}

// ---------------------------------------------------------------------------
// 1D Heat equation:  du/dt = alpha * d^2u/dx^2
// Explicit finite difference (forward Euler in time, central in space).
// u: temperature array (modified in-place), boundary values u[0] and u[N-1] held fixed.
// ---------------------------------------------------------------------------
pub fn heatEquation1D(u: []f64, dx: f64, dt: f64, alpha: f64, steps: usize) void {
    const n = u.len;
    if (n < 3) return;

    // Stability check: r = alpha*dt/dx^2 should be <= 0.5
    // We proceed regardless but the caller should ensure stability.

    // We need a temporary buffer; use a stack buffer for small arrays, else just
    // alternate two rows. For simplicity, allocate on stack up to 4096 elements.
    var buf: [4096]f64 = undefined;
    const tmp = buf[0..n];

    for (0..steps) |_| {
        @memcpy(tmp, u);
        const r = alpha * dt / (dx * dx);
        for (1..n - 1) |i| {
            u[i] = tmp[i] + r * (tmp[i + 1] - 2.0 * tmp[i] + tmp[i - 1]);
        }
        // Boundaries remain fixed (Dirichlet)
    }
}

// ---------------------------------------------------------------------------
// 1D Wave equation:  d^2u/dt^2 = c^2 * d^2u/dx^2
// Explicit finite difference. Requires current (u) and previous (u_prev) time steps.
// Boundaries held fixed (Dirichlet).
// ---------------------------------------------------------------------------
pub fn waveEquation1D(u: []f64, u_prev: []f64, dx: f64, dt: f64, c: f64, steps: usize) void {
    const n = u.len;
    if (n < 3) return;

    var buf: [4096]f64 = undefined;
    const tmp = buf[0..n];
    const r2 = (c * dt / dx) * (c * dt / dx);

    for (0..steps) |_| {
        @memcpy(tmp, u);
        for (1..n - 1) |i| {
            const u_new = 2.0 * u[i] - u_prev[i] + r2 * (u[i + 1] - 2.0 * u[i] + u[i - 1]);
            u_prev[i] = u[i]; // shift: prev <- current
            u[i] = u_new;
        }
        // Update boundaries in prev (they stay fixed)
        u_prev[0] = tmp[0];
        u_prev[n - 1] = tmp[n - 1];
    }
}

// ===========================================================================
// Tests
// ===========================================================================
test "Verlet energy conservation - harmonic oscillator" {
    // Single particle on a spring: F = -k*x, k=1, m=1
    // Analytical: E = 0.5*k*x^2 + 0.5*m*v^2 = const
    var particles = [_]Particle{
        .{
            .pos = .{ .x = 1.0 },
            .vel = .{},
            .prev_pos = .{ .x = 1.0 },
            .mass = 1.0,
            .force = .{ .x = -1.0 }, // F = -k*x = -1*1 = -1
        },
    };

    const k: f64 = 1.0;
    const dt: f64 = 0.001;
    const initial_energy = 0.5 * k * particles[0].pos.x * particles[0].pos.x +
        particles[0].kineticEnergy();

    for (0..10000) |_| {
        verletIntegrate(&particles, dt);
        // Recompute spring force
        particles[0].force = .{ .x = -k * particles[0].pos.x };
    }

    const final_energy = 0.5 * k * particles[0].pos.x * particles[0].pos.x +
        particles[0].kineticEnergy();

    // Energy should be conserved to high precision with Verlet
    try testing.expect(@abs(final_energy - initial_energy) / initial_energy < 1e-4);
}

test "leapfrog integration - harmonic oscillator" {
    var particles = [_]Particle{
        .{
            .pos = .{ .x = 1.0 },
            .vel = .{},
            .prev_pos = .{ .x = 1.0 },
            .mass = 1.0,
            .force = .{ .x = -1.0 },
        },
    };

    const k: f64 = 1.0;
    const dt: f64 = 0.001;
    const initial_energy = 0.5 * k * 1.0 + 0.0;

    for (0..10000) |_| {
        particles[0].force = .{ .x = -k * particles[0].pos.x };
        leapfrogIntegrate(&particles, dt);
    }

    const final_energy = 0.5 * k * particles[0].pos.x * particles[0].pos.x +
        particles[0].kineticEnergy();

    try testing.expect(@abs(final_energy - initial_energy) / initial_energy < 1e-4);
}

test "gravity force direction and magnitude" {
    const p1 = Particle{ .pos = .{}, .vel = .{}, .prev_pos = .{}, .mass = 1e10, .force = .{} };
    const p2 = Particle{ .pos = .{ .x = 1.0 }, .vel = .{}, .prev_pos = .{}, .mass = 1e10, .force = .{} };

    const f = gravityForce(&p1, &p2);

    // Force should point in +x direction (toward p2)
    try testing.expect(f.x > 0.0);
    try testing.expect(@abs(f.y) < 1e-20);
    try testing.expect(@abs(f.z) < 1e-20);

    // F = G*m1*m2/r^2
    const expected = G_CONST * 1e10 * 1e10 / 1.0;
    try testing.expect(@abs(f.x - expected) / expected < 1e-10);
}

test "spring force" {
    const p1 = Particle{ .pos = .{}, .vel = .{}, .prev_pos = .{}, .mass = 1.0, .force = .{} };
    const p2 = Particle{ .pos = .{ .x = 2.0 }, .vel = .{}, .prev_pos = .{}, .mass = 1.0, .force = .{} };

    const f = springForce(&p1, &p2, 10.0, 1.0);

    // Spring stretched by 1.0, force = k*(dist-rest) = 10*(2-1) = 10 in +x
    try testing.expect(@abs(f.x - 10.0) < 1e-10);
}

test "simple pendulum small angle" {
    // For small angles, period T ≈ 2*pi*sqrt(L/g)
    // Integrate and check period
    const g: f64 = 9.81;
    const L: f64 = 1.0;
    const dt: f64 = 0.0001;
    var theta: f64 = 0.1; // small angle
    var omega: f64 = 0.0;

    // Integrate with RK4 for one full period
    const expected_period = 2.0 * math.pi * @sqrt(L / g);
    const num_steps: usize = @intFromFloat(@ceil(expected_period / dt));

    var crossed_zero: u32 = 0;
    var prev_theta = theta;
    var crossing_time: f64 = 0.0;

    for (0..num_steps * 2) |step| {
        const k1 = pendulumODE(theta, omega, g, L);
        const k2 = pendulumODE(theta + 0.5 * dt * k1.dtheta, omega + 0.5 * dt * k1.domega, g, L);
        const k3 = pendulumODE(theta + 0.5 * dt * k2.dtheta, omega + 0.5 * dt * k2.domega, g, L);
        const k4 = pendulumODE(theta + dt * k3.dtheta, omega + dt * k3.domega, g, L);

        theta += dt / 6.0 * (k1.dtheta + 2.0 * k2.dtheta + 2.0 * k3.dtheta + k4.dtheta);
        omega += dt / 6.0 * (k1.domega + 2.0 * k2.domega + 2.0 * k3.domega + k4.domega);

        // Detect zero crossings (positive to negative)
        if (prev_theta > 0.0 and theta <= 0.0) {
            crossed_zero += 1;
            if (crossed_zero == 2) {
                crossing_time = @as(f64, @floatFromInt(step)) * dt;
                break;
            }
        }
        prev_theta = theta;
    }

    // Two downward zero crossings = one full period
    try testing.expect(@abs(crossing_time - expected_period) / expected_period < 0.01);
}

test "heat equation convergence to steady state" {
    // Rod with T=100 at left, T=0 at right. Steady state is linear.
    const n: usize = 51;
    var u: [n]f64 = undefined;
    u[0] = 100.0;
    for (1..n - 1) |i| {
        u[i] = 0.0;
    }
    u[n - 1] = 0.0;

    const dx: f64 = 1.0 / @as(f64, @floatFromInt(n - 1));
    const alpha: f64 = 0.01;
    const dt: f64 = 0.4 * dx * dx / alpha; // just under stability limit

    // Run many steps to approach steady state
    heatEquation1D(&u, dx, dt, alpha, 50000);

    // Steady state should be linear: u(x) = 100*(1 - x)
    for (1..n - 1) |i| {
        const x = @as(f64, @floatFromInt(i)) * dx;
        const expected = 100.0 * (1.0 - x);
        try testing.expect(@abs(u[i] - expected) < 1.0);
    }
}

test "wave equation symmetry" {
    // Symmetric initial pulse should remain symmetric
    const n: usize = 101;
    var u: [n]f64 = undefined;
    var u_prev: [n]f64 = undefined;

    const mid = n / 2;
    for (0..n) |i| {
        const x = @as(f64, @floatFromInt(i)) - @as(f64, @floatFromInt(mid));
        u[i] = @exp(-x * x / 10.0);
        u_prev[i] = u[i]; // zero initial velocity
    }
    u[0] = 0.0;
    u[n - 1] = 0.0;
    u_prev[0] = 0.0;
    u_prev[n - 1] = 0.0;

    const dx: f64 = 0.1;
    const c: f64 = 1.0;
    const dt: f64 = 0.5 * dx / c; // CFL condition

    waveEquation1D(&u, &u_prev, dx, dt, c, 100);

    // Check symmetry: u[mid-k] ≈ u[mid+k]
    for (1..mid) |k| {
        if (mid + k < n) {
            try testing.expect(@abs(u[mid - k] - u[mid + k]) < 1e-10);
        }
    }
}

test "double pendulum energy conservation" {
    // For a conservative system, total energy should be approximately conserved
    const m1: f64 = 1.0;
    const m2: f64 = 1.0;
    const L1: f64 = 1.0;
    const L2: f64 = 1.0;
    const g: f64 = 9.81;
    const dt: f64 = 0.0001;

    var state = DoublePendulumState{
        .theta1 = 0.5,
        .omega1 = 0.0,
        .theta2 = 0.3,
        .omega2 = 0.0,
    };

    // Total energy of double pendulum
    const energy = struct {
        fn calc(s: DoublePendulumState, m1_: f64, m2_: f64, L1_: f64, L2_: f64, g_: f64) f64 {
            const c1 = @cos(s.theta1);
            const c2 = @cos(s.theta2);
            // Kinetic energy
            const T = 0.5 * (m1_ + m2_) * L1_ * L1_ * s.omega1 * s.omega1 +
                0.5 * m2_ * L2_ * L2_ * s.omega2 * s.omega2 +
                m2_ * L1_ * L2_ * s.omega1 * s.omega2 * @cos(s.theta1 - s.theta2);
            // Potential energy (reference at pivot)
            const V = -(m1_ + m2_) * g_ * L1_ * c1 - m2_ * g_ * L2_ * c2;
            return T + V;
        }
    }.calc;

    const E0 = energy(state, m1, m2, L1, L2, g);

    for (0..10000) |_| {
        state = doublePendulumStep(state, dt, m1, m2, L1, L2, g);
    }

    const E1 = energy(state, m1, m2, L1, L2, g);

    try testing.expect(@abs(E1 - E0) / @abs(E0) < 1e-6);
}
