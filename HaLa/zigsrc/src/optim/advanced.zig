const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Simulated Annealing
// ═══════════════════════════════════════════════════════════════════

pub fn metropolisAccept(delta_e: f64, temperature: f64, rand_val: f64) bool {
    if (delta_e < 0) return true;
    return rand_val < @exp(-delta_e / temperature);
}

pub fn simulatedAnnealing(
    objective: *const fn ([]const f64) f64,
    x0: []const f64,
    result: []f64,
    dim: usize,
    max_iter: usize,
    t_init: f64,
    t_min: f64,
    cooling: f64,
) f64 {
    for (0..dim) |i| result[i] = x0[i];
    var best_val = objective(result[0..dim]);
    var current_val = best_val;
    var temp = t_init;

    // Simple LCG PRNG
    var seed: u64 = 12345;
    const lcg = struct {
        fn next(s: *u64) f64 {
            s.* = s.* *% 6364136223846793005 +% 1442695040888963407;
            return @as(f64, @floatFromInt(s.* >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
        }
    };

    var candidate: [32]f64 = undefined;
    var iter: usize = 0;
    while (iter < max_iter and temp > t_min) : (iter += 1) {
        // Generate neighbor
        for (0..dim) |i| {
            candidate[i] = result[i] + temp * (lcg.next(&seed) - 0.5) * 2.0;
        }

        const cand_val = objective(candidate[0..dim]);
        const delta = cand_val - current_val;

        if (metropolisAccept(delta, temp, lcg.next(&seed))) {
            for (0..dim) |i| result[i] = candidate[i];
            current_val = cand_val;
            if (current_val < best_val) {
                best_val = current_val;
            }
        }

        temp *= cooling;
    }
    return best_val;
}

// ═══════════════════════════════════════════════════════════════════
// L-BFGS
// ═══════════════════════════════════════════════════════════════════

pub fn numericalGradient(
    f: *const fn ([]const f64) f64,
    x: []const f64,
    grad: []f64,
    dim: usize,
    eps: f64,
) void {
    var x_plus: [32]f64 = undefined;
    var x_minus: [32]f64 = undefined;
    for (0..dim) |i| {
        for (0..dim) |j| {
            x_plus[j] = x[j];
            x_minus[j] = x[j];
        }
        x_plus[i] += eps;
        x_minus[i] -= eps;
        grad[i] = (f(x_plus[0..dim]) - f(x_minus[0..dim])) / (2.0 * eps);
    }
}

pub fn lbfgs(
    f: *const fn ([]const f64) f64,
    x0: []const f64,
    result: []f64,
    dim: usize,
    max_iter: usize,
    m: usize,
    tol: f64,
) f64 {
    // L-BFGS with backtracking line search
    for (0..dim) |i| result[i] = x0[i];

    // History storage (simplified, max m=8, dim=32)
    var s_hist: [8][32]f64 = undefined;
    var y_hist: [8][32]f64 = undefined;
    var rho: [8]f64 = undefined;
    var hist_count: usize = 0;

    var grad: [32]f64 = undefined;
    var prev_grad: [32]f64 = undefined;
    var direction: [32]f64 = undefined;

    numericalGradient(f, result[0..dim], &grad, dim, 1e-7);

    for (0..max_iter) |iter| {
        // Check convergence
        var grad_norm: f64 = 0;
        for (0..dim) |i| grad_norm += grad[i] * grad[i];
        if (@sqrt(grad_norm) < tol) break;

        // Two-loop recursion
        for (0..dim) |i| direction[i] = -grad[i];

        if (hist_count > 0) {
            var alpha: [8]f64 = undefined;
            const k = @min(hist_count, m);

            // First loop (backward)
            var j: usize = k;
            while (j > 0) {
                j -= 1;
                var dot: f64 = 0;
                for (0..dim) |i| dot += s_hist[j][i] * direction[i];
                alpha[j] = rho[j] * dot;
                for (0..dim) |i| direction[i] -= alpha[j] * y_hist[j][i];
            }

            // Scale
            var ys: f64 = 0;
            var yy: f64 = 0;
            for (0..dim) |i| {
                ys += y_hist[k - 1][i] * s_hist[k - 1][i];
                yy += y_hist[k - 1][i] * y_hist[k - 1][i];
            }
            const gamma = if (yy > 0) ys / yy else 1.0;
            for (0..dim) |i| direction[i] *= gamma;

            // Second loop (forward)
            for (0..k) |jj| {
                var dot: f64 = 0;
                for (0..dim) |i| dot += y_hist[jj][i] * direction[i];
                const beta = rho[jj] * dot;
                for (0..dim) |i| direction[i] += (alpha[jj] - beta) * s_hist[jj][i];
            }
        }

        // Backtracking line search
        var step: f64 = 1.0;
        const f_val = f(result[0..dim]);
        var dir_grad: f64 = 0;
        for (0..dim) |i| dir_grad += direction[i] * grad[i];

        var new_x: [32]f64 = undefined;
        while (step > 1e-20) {
            for (0..dim) |i| new_x[i] = result[i] + step * direction[i];
            const new_f = f(new_x[0..dim]);
            if (new_f <= f_val + 1e-4 * step * dir_grad) break;
            step *= 0.5;
        }

        // Update history
        for (0..dim) |i| prev_grad[i] = grad[i];
        for (0..dim) |i| result[i] = new_x[i];
        numericalGradient(f, result[0..dim], &grad, dim, 1e-7);

        const idx = if (hist_count < m) hist_count else m - 1;
        if (hist_count >= m) {
            // Shift history
            for (0..m - 1) |ii| {
                for (0..dim) |d| {
                    s_hist[ii][d] = s_hist[ii + 1][d];
                    y_hist[ii][d] = y_hist[ii + 1][d];
                }
                rho[ii] = rho[ii + 1];
            }
        }

        var sy: f64 = 0;
        for (0..dim) |i| {
            s_hist[idx][i] = step * direction[i];
            y_hist[idx][i] = grad[i] - prev_grad[i];
            sy += s_hist[idx][i] * y_hist[idx][i];
        }
        rho[idx] = if (sy > 0) 1.0 / sy else 0;

        if (hist_count < m) hist_count += 1;
        _ = iter;
    }

    return f(result[0..dim]);
}

// ═══════════════════════════════════════════════════════════════════
// PSO — Particle Swarm Optimization
// ═══════════════════════════════════════════════════════════════════

pub const Particle = struct {
    position: [32]f64 = [_]f64{0} ** 32,
    velocity: [32]f64 = [_]f64{0} ** 32,
    best_pos: [32]f64 = [_]f64{0} ** 32,
    best_val: f64 = math.inf(f64),
};

pub fn pso(
    objective: *const fn ([]const f64) f64,
    dim: usize,
    lower: []const f64,
    upper: []const f64,
    num_particles: usize,
    max_iter: usize,
    result: []f64,
) f64 {
    var particles: [50]Particle = undefined;
    var global_best: [32]f64 = undefined;
    var global_best_val: f64 = math.inf(f64);

    // LCG PRNG
    var seed: u64 = 42;
    const rand01 = struct {
        fn next(s: *u64) f64 {
            s.* = s.* *% 6364136223846793005 +% 1442695040888963407;
            return @as(f64, @floatFromInt(s.* >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
        }
    };

    // Initialize particles
    const np = @min(num_particles, 50);
    for (0..np) |p| {
        for (0..dim) |d| {
            particles[p].position[d] = lower[d] + rand01.next(&seed) * (upper[d] - lower[d]);
            particles[p].velocity[d] = (rand01.next(&seed) - 0.5) * (upper[d] - lower[d]) * 0.1;
            particles[p].best_pos[d] = particles[p].position[d];
        }
        particles[p].best_val = objective(particles[p].position[0..dim]);
        if (particles[p].best_val < global_best_val) {
            global_best_val = particles[p].best_val;
            for (0..dim) |d| global_best[d] = particles[p].position[d];
        }
    }

    const w = 0.729; // inertia
    const c1 = 1.49445; // cognitive
    const c2 = 1.49445; // social

    for (0..max_iter) |_| {
        for (0..np) |p| {
            for (0..dim) |d| {
                const r1 = rand01.next(&seed);
                const r2 = rand01.next(&seed);
                particles[p].velocity[d] = w * particles[p].velocity[d] +
                    c1 * r1 * (particles[p].best_pos[d] - particles[p].position[d]) +
                    c2 * r2 * (global_best[d] - particles[p].position[d]);
                particles[p].position[d] += particles[p].velocity[d];
                // Clamp
                particles[p].position[d] = @max(lower[d], @min(upper[d], particles[p].position[d]));
            }

            const val = objective(particles[p].position[0..dim]);
            if (val < particles[p].best_val) {
                particles[p].best_val = val;
                for (0..dim) |d| particles[p].best_pos[d] = particles[p].position[d];
                if (val < global_best_val) {
                    global_best_val = val;
                    for (0..dim) |d| global_best[d] = particles[p].position[d];
                }
            }
        }
    }

    for (0..dim) |d| result[d] = global_best[d];
    return global_best_val;
}

// ═══════════════════════════════════════════════════════════════════
// Nelder-Mead Simplex
// ═══════════════════════════════════════════════════════════════════

pub fn nelderMead(
    objective: *const fn ([]const f64) f64,
    x0: []const f64,
    result: []f64,
    dim: usize,
    max_iter: usize,
    tol: f64,
) f64 {
    const n = dim;
    const np1 = n + 1;

    // Initialize simplex
    var simplex: [33][32]f64 = undefined;
    var values: [33]f64 = undefined;

    for (0..n) |i| simplex[0][i] = x0[i];
    values[0] = objective(simplex[0][0..n]);

    for (0..n) |j| {
        for (0..n) |i| simplex[j + 1][i] = x0[i];
        simplex[j + 1][j] += 1.0;
        values[j + 1] = objective(simplex[j + 1][0..n]);
    }

    for (0..max_iter) |_| {
        // Sort by value (simple bubble sort)
        for (0..np1) |i| {
            for (i + 1..np1) |j| {
                if (values[j] < values[i]) {
                    const tmp_v = values[i];
                    values[i] = values[j];
                    values[j] = tmp_v;
                    for (0..n) |d| {
                        const tmp = simplex[i][d];
                        simplex[i][d] = simplex[j][d];
                        simplex[j][d] = tmp;
                    }
                }
            }
        }

        // Check convergence
        if (values[np1 - 1] - values[0] < tol) break;

        // Centroid (excluding worst)
        var centroid: [32]f64 = [_]f64{0} ** 32;
        for (0..n) |i| {
            for (0..n) |d| centroid[d] += simplex[i][d];
        }
        for (0..n) |d| centroid[d] /= @as(f64, @floatFromInt(n));

        // Reflection
        var reflected: [32]f64 = undefined;
        for (0..n) |d| reflected[d] = centroid[d] + 1.0 * (centroid[d] - simplex[np1 - 1][d]);
        const fr = objective(reflected[0..n]);

        if (fr < values[0]) {
            // Expansion
            var expanded: [32]f64 = undefined;
            for (0..n) |d| expanded[d] = centroid[d] + 2.0 * (reflected[d] - centroid[d]);
            const fe = objective(expanded[0..n]);
            if (fe < fr) {
                for (0..n) |d| simplex[np1 - 1][d] = expanded[d];
                values[np1 - 1] = fe;
            } else {
                for (0..n) |d| simplex[np1 - 1][d] = reflected[d];
                values[np1 - 1] = fr;
            }
        } else if (fr < values[np1 - 2]) {
            for (0..n) |d| simplex[np1 - 1][d] = reflected[d];
            values[np1 - 1] = fr;
        } else {
            // Contraction
            var contracted: [32]f64 = undefined;
            for (0..n) |d| contracted[d] = centroid[d] + 0.5 * (simplex[np1 - 1][d] - centroid[d]);
            const fc = objective(contracted[0..n]);
            if (fc < values[np1 - 1]) {
                for (0..n) |d| simplex[np1 - 1][d] = contracted[d];
                values[np1 - 1] = fc;
            } else {
                // Shrink
                for (1..np1) |i| {
                    for (0..n) |d| {
                        simplex[i][d] = simplex[0][d] + 0.5 * (simplex[i][d] - simplex[0][d]);
                    }
                    values[i] = objective(simplex[i][0..n]);
                }
            }
        }
    }

    for (0..n) |d| result[d] = simplex[0][d];
    return values[0];
}

// ═══════════════════════════════════════════════════════════════════
// Numerical Hessian (2D)
// ═══════════════════════════════════════════════════════════════════

pub fn numericalHessian2D(
    f: *const fn ([]const f64) f64,
    x: []const f64,
    hessian: *[4]f64,
    eps: f64,
) void {
    var xpp: [2]f64 = undefined;
    var xpm: [2]f64 = undefined;
    var xmp: [2]f64 = undefined;
    var xmm: [2]f64 = undefined;

    for (0..2) |i| {
        for (0..2) |j| {
            for (0..2) |k| {
                xpp[k] = x[k];
                xpm[k] = x[k];
                xmp[k] = x[k];
                xmm[k] = x[k];
            }
            xpp[i] += eps;
            xpp[j] += eps;
            xpm[i] += eps;
            xpm[j] -= eps;
            xmp[i] -= eps;
            xmp[j] += eps;
            xmm[i] -= eps;
            xmm[j] -= eps;
            hessian[i * 2 + j] = (f(&xpp) - f(&xpm) - f(&xmp) + f(&xmm)) / (4.0 * eps * eps);
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

fn rosenbrock(x: []const f64) f64 {
    const a = x[0] - 1.0;
    const b = x[1] - x[0] * x[0];
    return a * a + 100.0 * b * b;
}

fn sphere(x: []const f64) f64 {
    var sum: f64 = 0;
    for (x) |v| sum += v * v;
    return sum;
}

test "numerical gradient" {
    const x = [_]f64{ 1.0, 1.0 };
    var grad: [2]f64 = undefined;
    numericalGradient(&sphere, &x, &grad, 2, 1e-7);
    try testing.expectApproxEqAbs(grad[0], 2.0, 1e-5);
    try testing.expectApproxEqAbs(grad[1], 2.0, 1e-5);
}

test "lbfgs on sphere" {
    const x0 = [_]f64{ 5.0, 3.0 };
    var result: [2]f64 = undefined;
    const val = lbfgs(&sphere, &x0, &result, 2, 100, 5, 1e-8);
    try testing.expect(val < 1e-10);
    try testing.expectApproxEqAbs(result[0], 0.0, 1e-4);
    try testing.expectApproxEqAbs(result[1], 0.0, 1e-4);
}

test "nelder-mead on sphere" {
    const x0 = [_]f64{ 3.0, 4.0 };
    var result: [2]f64 = undefined;
    const val = nelderMead(&sphere, &x0, &result, 2, 500, 1e-10);
    try testing.expect(val < 1e-6);
}

test "pso on sphere" {
    const lower = [_]f64{ -10, -10 };
    const upper = [_]f64{ 10, 10 };
    var result: [2]f64 = undefined;
    const val = pso(&sphere, 2, &lower, &upper, 20, 100, &result);
    try testing.expect(val < 1.0);
}

test "simulated annealing on sphere" {
    const x0 = [_]f64{ 5.0, 5.0 };
    var result: [2]f64 = undefined;
    const val = simulatedAnnealing(&sphere, &x0, &result, 2, 5000, 100.0, 0.001, 0.995);
    try testing.expect(val < 5.0);
}

test "metropolis accept" {
    // Always accept improvements
    try testing.expect(metropolisAccept(-1.0, 1.0, 0.5));
    // Never accept very bad moves at low temp
    try testing.expect(!metropolisAccept(100.0, 0.001, 0.5));
}

test "numerical hessian" {
    const x = [_]f64{ 0.0, 0.0 };
    var hess: [4]f64 = undefined;
    numericalHessian2D(&sphere, &x, &hess, 1e-4);
    try testing.expectApproxEqAbs(hess[0], 2.0, 1e-3);
    try testing.expectApproxEqAbs(hess[3], 2.0, 1e-3);
    try testing.expectApproxEqAbs(hess[1], 0.0, 1e-3);
}
