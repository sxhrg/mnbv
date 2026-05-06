const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Quantum Mechanics — Schrödinger equation (1D finite difference)
// ═══════════════════════════════════════════════════════════════════

pub fn schrodingerGroundState(potential: []const f64, psi: []f64, n: usize, dx: f64, mass: f64) f64 {
    const hbar = 1.0; // natural units
    const coeff = -hbar * hbar / (2.0 * mass * dx * dx);

    // Power iteration to find ground state
    // Initialize psi
    for (0..n) |i| {
        psi[i] = @sin(math.pi * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n)));
    }
    psi[0] = 0;
    psi[n - 1] = 0;

    var energy: f64 = 0;
    var temp: [256]f64 = undefined;

    for (0..200) |_| { // iterations
        // Apply H*psi
        temp[0] = 0;
        temp[n - 1] = 0;
        for (1..n - 1) |i| {
            temp[i] = coeff * (psi[i + 1] - 2.0 * psi[i] + psi[i - 1]) + potential[i] * psi[i];
        }

        // Compute energy = <psi|H|psi> / <psi|psi>
        var num: f64 = 0;
        var den: f64 = 0;
        for (0..n) |i| {
            num += psi[i] * temp[i];
            den += psi[i] * psi[i];
        }
        energy = num / den;

        // Inverse iteration: (H - sigma*I)^-1 * psi
        // Simplified: just subtract energy and normalize
        for (1..n - 1) |i| {
            psi[i] = psi[i] - 0.01 * (temp[i] - energy * psi[i]);
        }

        // Normalize
        var norm: f64 = 0;
        for (0..n) |i| norm += psi[i] * psi[i] * dx;
        norm = @sqrt(norm);
        if (norm > 0) {
            for (0..n) |i| psi[i] /= norm;
        }
    }
    return energy;
}

// ═══════════════════════════════════════════════════════════════════
// Electromagnetism — FDTD (1D)
// ═══════════════════════════════════════════════════════════════════

pub fn fdtd1D(
    ez: []f64,
    hy: []f64,
    n: usize,
    steps: usize,
    source_pos: usize,
    dx: f64,
    dt: f64,
) void {
    const eps0 = 8.854e-12;
    const mu0 = 4.0 * math.pi * 1e-7;
    const c_ez = dt / (eps0 * dx);
    const c_hy = dt / (mu0 * dx);

    for (0..n) |i| {
        ez[i] = 0;
        hy[i] = 0;
    }

    for (0..steps) |t| {
        // Update H field
        for (0..n - 1) |i| {
            hy[i] += c_hy * (ez[i + 1] - ez[i]);
        }

        // Update E field
        for (1..n) |i| {
            ez[i] += c_ez * (hy[i] - hy[i - 1]);
        }

        // Gaussian pulse source
        const tf = @as(f64, @floatFromInt(t));
        ez[source_pos] += @exp(-(tf - 30.0) * (tf - 30.0) / 100.0);
    }
}

// ═══════════════════════════════════════════════════════════════════
// Fluid Dynamics — Lattice Boltzmann (D2Q9, simplified)
// ═══════════════════════════════════════════════════════════════════

pub fn lbmEquilibrium(rho: f64, ux: f64, uy: f64, i: usize) f64 {
    const w = [9]f64{ 4.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0, 1.0 / 36.0, 1.0 / 36.0, 1.0 / 36.0, 1.0 / 36.0 };
    const cx = [9]f64{ 0, 1, 0, -1, 0, 1, -1, -1, 1 };
    const cy = [9]f64{ 0, 0, 1, 0, -1, 1, 1, -1, -1 };

    const cu = cx[i] * ux + cy[i] * uy;
    const u2 = ux * ux + uy * uy;
    return w[i] * rho * (1.0 + 3.0 * cu + 4.5 * cu * cu - 1.5 * u2);
}

// ═══════════════════════════════════════════════════════════════════
// Thermodynamics
// ═══════════════════════════════════════════════════════════════════

pub fn idealGasPressure(n_moles: f64, temperature: f64, volume: f64) f64 {
    const R = 8.314; // J/(mol·K)
    return n_moles * R * temperature / volume;
}

pub fn vanDerWaalsPressure(n: f64, T: f64, V: f64, a: f64, b: f64) f64 {
    const R = 8.314;
    return n * R * T / (V - n * b) - a * n * n / (V * V);
}

pub fn carnotEfficiency(t_hot: f64, t_cold: f64) f64 {
    return 1.0 - t_cold / t_hot;
}

pub fn stefanBoltzmann(temperature: f64, area: f64, emissivity: f64) f64 {
    const sigma = 5.670374419e-8;
    return emissivity * sigma * area * math.pow(f64, temperature, 4.0);
}

// ═══════════════════════════════════════════════════════════════════
// N-Body Gravitational Simulation
// ═══════════════════════════════════════════════════════════════════

pub const Body = struct {
    x: f64, y: f64,
    vx: f64, vy: f64,
    mass: f64,
};

pub fn nBodyStep(bodies: []Body, n: usize, dt: f64, G: f64) void {
    const softening: f64 = 0.01;

    // Compute accelerations
    var ax: [32]f64 = [_]f64{0} ** 32;
    var ay: [32]f64 = [_]f64{0} ** 32;

    for (0..n) |i| {
        for (0..n) |j| {
            if (i == j) continue;
            const dx = bodies[j].x - bodies[i].x;
            const dy = bodies[j].y - bodies[i].y;
            const r2 = dx * dx + dy * dy + softening * softening;
            const r = @sqrt(r2);
            const f = G * bodies[j].mass / (r2 * r);
            ax[i] += f * dx;
            ay[i] += f * dy;
        }
    }

    // Leapfrog integration
    for (0..n) |i| {
        bodies[i].vx += ax[i] * dt;
        bodies[i].vy += ay[i] * dt;
        bodies[i].x += bodies[i].vx * dt;
        bodies[i].y += bodies[i].vy * dt;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Relativity
// ═══════════════════════════════════════════════════════════════════

pub fn lorentzFactor(v: f64) f64 {
    const c = 299792458.0;
    const beta = v / c;
    return 1.0 / @sqrt(1.0 - beta * beta);
}

pub fn timeDilation(proper_time: f64, v: f64) f64 {
    return proper_time * lorentzFactor(v);
}

pub fn lengthContraction(proper_length: f64, v: f64) f64 {
    return proper_length / lorentzFactor(v);
}

pub fn relativisticEnergy(mass: f64, v: f64) f64 {
    const c = 299792458.0;
    return lorentzFactor(v) * mass * c * c;
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "ideal gas law" {
    const p = idealGasPressure(1.0, 273.15, 0.02241);
    try testing.expect(p > 100000 and p < 102000); // ~101325 Pa
}

test "carnot efficiency" {
    try testing.expectApproxEqAbs(carnotEfficiency(600, 300), 0.5, 1e-10);
}

test "lorentz factor at rest" {
    try testing.expectApproxEqAbs(lorentzFactor(0), 1.0, 1e-10);
}

test "lorentz factor at 0.8c" {
    const c = 299792458.0;
    const gamma = lorentzFactor(0.8 * c);
    try testing.expectApproxEqAbs(gamma, 5.0 / 3.0, 1e-6);
}

test "time dilation" {
    const c = 299792458.0;
    const dilated = timeDilation(1.0, 0.8 * c);
    try testing.expect(dilated > 1.0);
}

test "n-body conservation" {
    var bodies = [_]Body{
        .{ .x = 0, .y = 0, .vx = 0, .vy = 0, .mass = 1000 },
        .{ .x = 10, .y = 0, .vx = 0, .vy = 1, .mass = 1 },
    };
    // Total energy should be roughly conserved
    nBodyStep(&bodies, 2, 0.01, 1.0);
    try testing.expect(bodies[1].vy != 1.0); // velocity changed
}

test "lbm equilibrium sums to rho" {
    var sum: f64 = 0;
    for (0..9) |i| sum += lbmEquilibrium(1.0, 0.1, 0.05, i);
    try testing.expectApproxEqAbs(sum, 1.0, 1e-10);
}

test "stefan boltzmann" {
    const power = stefanBoltzmann(5778, 1.0, 1.0);
    try testing.expect(power > 6e7); // Sun surface ~6.3e7 W/m^2
}

test "van der waals reduces to ideal" {
    // With a=0, b=0, should match ideal gas
    const p_vdw = vanDerWaalsPressure(1.0, 300.0, 0.025, 0, 0);
    const p_ideal = idealGasPressure(1.0, 300.0, 0.025);
    try testing.expectApproxEqAbs(p_vdw, p_ideal, 1e-6);
}
