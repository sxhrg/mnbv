const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;

// ============================================================================
// Core Types
// ============================================================================

pub const ObjectiveFn = *const fn (x: []const f64) f64;
pub const GradientFn = *const fn (x: []const f64, grad: []f64) void;

pub const OptimOptions = struct {
    max_iter: u32 = 1000,
    tol: f64 = 1e-8,
    step_size: f64 = 1.0,
    verbose: bool = false,
};

pub const OptimResult = struct {
    x: []f64,
    fun: f64,
    iterations: u32,
    converged: bool,
    allocator: Allocator,

    pub fn deinit(self: *OptimResult) void {
        self.allocator.free(self.x);
    }
};

pub const Bounds = struct {
    lower: []const f64,
    upper: []const f64,
};

pub const DEOptions = struct {
    max_iter: u32 = 1000,
    tol: f64 = 1e-8,
    pop_size: u32 = 50,
    mutation_factor: f64 = 0.8,
    crossover_prob: f64 = 0.9,
    seed: u64 = 42,
    verbose: bool = false,
};

pub const SAOptions = struct {
    max_iter: u32 = 10000,
    tol: f64 = 1e-8,
    initial_temp: f64 = 1000.0,
    cooling_rate: f64 = 0.995,
    step_size: f64 = 1.0,
    seed: u64 = 42,
    verbose: bool = false,
};

pub const LPResult = struct {
    x: []f64,
    objective: f64,
    feasible: bool,
    iterations: u32,
    allocator: Allocator,

    pub fn deinit(self: *LPResult) void {
        self.allocator.free(self.x);
    }
};

// ============================================================================
// Gradient Descent
// ============================================================================

pub fn gradientDescent(
    allocator: Allocator,
    objective: ObjectiveFn,
    gradient: GradientFn,
    x0: []const f64,
    options: OptimOptions,
) !OptimResult {
    const n = x0.len;
    var x = try allocator.alloc(f64, n);
    @memcpy(x, x0);

    var grad = try allocator.alloc(f64, n);
    defer allocator.free(grad);

    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        gradient(x, grad);

        // Compute gradient norm
        var grad_norm: f64 = 0.0;
        for (grad) |g| {
            grad_norm += g * g;
        }
        grad_norm = @sqrt(grad_norm);

        if (grad_norm < options.tol) {
            converged = true;
            break;
        }

        // Update x
        for (x, 0..) |*xi, i| {
            xi.* -= options.step_size * grad[i];
        }
    }

    return OptimResult{
        .x = x,
        .fun = objective(x),
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

// ============================================================================
// Newton's Method
// ============================================================================

pub const HessianFn = *const fn (x: []const f64, hess: []f64) void;

pub fn newton(
    allocator: Allocator,
    objective: ObjectiveFn,
    gradient: GradientFn,
    hessian: HessianFn,
    x0: []const f64,
    options: OptimOptions,
) !OptimResult {
    const n = x0.len;
    var x = try allocator.alloc(f64, n);
    @memcpy(x, x0);

    var grad = try allocator.alloc(f64, n);
    defer allocator.free(grad);

    var hess = try allocator.alloc(f64, n * n);
    defer allocator.free(hess);

    var dx = try allocator.alloc(f64, n);
    defer allocator.free(dx);

    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        gradient(x, grad);

        var grad_norm: f64 = 0.0;
        for (grad) |g| {
            grad_norm += g * g;
        }
        grad_norm = @sqrt(grad_norm);

        if (grad_norm < options.tol) {
            converged = true;
            break;
        }

        hessian(x, hess);

        // Solve H * dx = -grad using simple Gaussian elimination
        solveLinearSystem(n, hess, grad, dx);

        for (x, 0..) |*xi, i| {
            xi.* -= dx[i];
        }
    }

    return OptimResult{
        .x = x,
        .fun = objective(x),
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

fn solveLinearSystem(n: usize, a: []f64, b: []f64, x: []f64) void {
    // Gaussian elimination with partial pivoting
    var i: usize = 0;
    while (i < n) : (i += 1) {
        // Find pivot
        var max_val: f64 = @abs(a[i * n + i]);
        var max_row: usize = i;
        var k: usize = i + 1;
        while (k < n) : (k += 1) {
            const val = @abs(a[k * n + i]);
            if (val > max_val) {
                max_val = val;
                max_row = k;
            }
        }

        // Swap rows
        if (max_row != i) {
            var j: usize = 0;
            while (j < n) : (j += 1) {
                const tmp = a[i * n + j];
                a[i * n + j] = a[max_row * n + j];
                a[max_row * n + j] = tmp;
            }
            const tmp = b[i];
            b[i] = b[max_row];
            b[max_row] = tmp;
        }

        // Eliminate
        k = i + 1;
        while (k < n) : (k += 1) {
            if (@abs(a[i * n + i]) < 1e-12) continue;
            const factor = a[k * n + i] / a[i * n + i];
            var j: usize = i;
            while (j < n) : (j += 1) {
                a[k * n + j] -= factor * a[i * n + j];
            }
            b[k] -= factor * b[i];
        }
    }

    // Back substitution
    var ii: usize = n;
    while (ii > 0) {
        ii -= 1;
        x[ii] = b[ii];
        var j: usize = ii + 1;
        while (j < n) : (j += 1) {
            x[ii] -= a[ii * n + j] * x[j];
        }
        if (@abs(a[ii * n + ii]) > 1e-12) {
            x[ii] /= a[ii * n + ii];
        }
    }
}

// ============================================================================
// BFGS (Quasi-Newton)
// ============================================================================

pub fn bfgs(
    allocator: Allocator,
    objective: ObjectiveFn,
    gradient: GradientFn,
    x0: []const f64,
    options: OptimOptions,
) !OptimResult {
    const n = x0.len;
    var x = try allocator.alloc(f64, n);
    @memcpy(x, x0);

    var grad = try allocator.alloc(f64, n);
    defer allocator.free(grad);

    var grad_new = try allocator.alloc(f64, n);
    defer allocator.free(grad_new);

    var x_new = try allocator.alloc(f64, n);
    defer allocator.free(x_new);

    var s = try allocator.alloc(f64, n);
    defer allocator.free(s);

    var y = try allocator.alloc(f64, n);
    defer allocator.free(y);

    var direction = try allocator.alloc(f64, n);
    defer allocator.free(direction);

    // Initialize inverse Hessian approximation as identity
    var h_inv = try allocator.alloc(f64, n * n);
    defer allocator.free(h_inv);
    for (h_inv, 0..) |*v, idx| {
        const row = idx / n;
        const col = idx % n;
        v.* = if (row == col) @as(f64, 1.0) else @as(f64, 0.0);
    }

    gradient(x, grad);

    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        var grad_norm: f64 = 0.0;
        for (grad) |g| {
            grad_norm += g * g;
        }
        grad_norm = @sqrt(grad_norm);

        if (grad_norm < options.tol) {
            converged = true;
            break;
        }

        // direction = -H_inv * grad
        for (0..n) |i| {
            var sum: f64 = 0.0;
            for (0..n) |j| {
                sum += h_inv[i * n + j] * grad[j];
            }
            direction[i] = -sum;
        }

        // Line search (simple backtracking)
        var alpha: f64 = options.step_size;
        const f0 = objective(x);
        var dir_grad: f64 = 0.0;
        for (0..n) |i| {
            dir_grad += direction[i] * grad[i];
        }

        while (alpha > 1e-16) {
            for (0..n) |i| {
                x_new[i] = x[i] + alpha * direction[i];
            }
            if (objective(x_new) <= f0 + 1e-4 * alpha * dir_grad) break;
            alpha *= 0.5;
        }

        // s = x_new - x
        for (0..n) |i| {
            s[i] = x_new[i] - x[i];
            x[i] = x_new[i];
        }

        gradient(x, grad_new);

        // y = grad_new - grad
        for (0..n) |i| {
            y[i] = grad_new[i] - grad[i];
        }

        // Update H_inv using BFGS formula
        var sy: f64 = 0.0;
        for (0..n) |i| {
            sy += s[i] * y[i];
        }

        if (@abs(sy) > 1e-12) {
            const rho = 1.0 / sy;

            // H_inv = (I - rho*s*y') * H_inv * (I - rho*y*s') + rho*s*s'
            var tmp = try allocator.alloc(f64, n * n);
            defer allocator.free(tmp);

            // tmp = H_inv * y
            var hy = try allocator.alloc(f64, n);
            defer allocator.free(hy);
            for (0..n) |i| {
                var sum: f64 = 0.0;
                for (0..n) |j| {
                    sum += h_inv[i * n + j] * y[j];
                }
                hy[i] = sum;
            }

            var yhy: f64 = 0.0;
            for (0..n) |i| {
                yhy += y[i] * hy[i];
            }

            for (0..n) |i| {
                for (0..n) |j| {
                    h_inv[i * n + j] += rho * ((1.0 + rho * yhy) * s[i] * s[j] - hy[i] * s[j] - s[i] * hy[j]);
                }
            }
        }

        @memcpy(grad, grad_new);
    }

    return OptimResult{
        .x = x,
        .fun = objective(x),
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

// ============================================================================
// Nelder-Mead (Simplex)
// ============================================================================

pub fn nelderMead(
    allocator: Allocator,
    objective: ObjectiveFn,
    x0: []const f64,
    options: OptimOptions,
) !OptimResult {
    const n = x0.len;
    const np1 = n + 1;

    // Initialize simplex
    var simplex = try allocator.alloc([]f64, np1);
    defer {
        for (simplex) |vertex| {
            allocator.free(vertex);
        }
        allocator.free(simplex);
    }

    var fvals = try allocator.alloc(f64, np1);
    defer allocator.free(fvals);

    // First vertex is x0
    simplex[0] = try allocator.alloc(f64, n);
    @memcpy(simplex[0], x0);
    fvals[0] = objective(x0);

    // Other vertices: perturb each dimension
    for (1..np1) |i| {
        simplex[i] = try allocator.alloc(f64, n);
        @memcpy(simplex[i], x0);
        const delta: f64 = if (@abs(x0[i - 1]) > 1e-8) 0.05 * x0[i - 1] else 0.00025;
        simplex[i][i - 1] += delta;
        fvals[i] = objective(simplex[i]);
    }

    var centroid = try allocator.alloc(f64, n);
    defer allocator.free(centroid);

    var reflected = try allocator.alloc(f64, n);
    defer allocator.free(reflected);

    var expanded = try allocator.alloc(f64, n);
    defer allocator.free(expanded);

    var contracted = try allocator.alloc(f64, n);
    defer allocator.free(contracted);

    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        // Sort vertices by function value
        sortSimplex(simplex, fvals);

        // Check convergence
        const range = fvals[np1 - 1] - fvals[0];
        if (range < options.tol) {
            converged = true;
            break;
        }

        // Compute centroid (excluding worst)
        for (0..n) |j| {
            var sum: f64 = 0.0;
            for (0..n) |i| {
                sum += simplex[i][j];
            }
            centroid[j] = sum / @as(f64, @floatFromInt(n));
        }

        // Reflection
        for (0..n) |j| {
            reflected[j] = 2.0 * centroid[j] - simplex[np1 - 1][j];
        }
        const fr = objective(reflected);

        if (fr < fvals[0]) {
            // Expansion
            for (0..n) |j| {
                expanded[j] = 3.0 * centroid[j] - 2.0 * simplex[np1 - 1][j];
            }
            const fe = objective(expanded);
            if (fe < fr) {
                @memcpy(simplex[np1 - 1], expanded);
                fvals[np1 - 1] = fe;
            } else {
                @memcpy(simplex[np1 - 1], reflected);
                fvals[np1 - 1] = fr;
            }
        } else if (fr < fvals[np1 - 2]) {
            @memcpy(simplex[np1 - 1], reflected);
            fvals[np1 - 1] = fr;
        } else {
            // Contraction
            if (fr < fvals[np1 - 1]) {
                for (0..n) |j| {
                    contracted[j] = 0.5 * (centroid[j] + reflected[j]);
                }
                const fc = objective(contracted);
                if (fc <= fr) {
                    @memcpy(simplex[np1 - 1], contracted);
                    fvals[np1 - 1] = fc;
                    continue;
                }
            } else {
                for (0..n) |j| {
                    contracted[j] = 0.5 * (centroid[j] + simplex[np1 - 1][j]);
                }
                const fc = objective(contracted);
                if (fc < fvals[np1 - 1]) {
                    @memcpy(simplex[np1 - 1], contracted);
                    fvals[np1 - 1] = fc;
                    continue;
                }
            }

            // Shrink
            for (1..np1) |i| {
                for (0..n) |j| {
                    simplex[i][j] = 0.5 * (simplex[0][j] + simplex[i][j]);
                }
                fvals[i] = objective(simplex[i]);
            }
        }
    }

    var result_x = try allocator.alloc(f64, n);
    @memcpy(result_x, simplex[0]);

    return OptimResult{
        .x = result_x,
        .fun = fvals[0],
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

fn sortSimplex(simplex: [][]f64, fvals: []f64) void {
    const n = fvals.len;
    var i: usize = 0;
    while (i < n) : (i += 1) {
        var j: usize = i + 1;
        while (j < n) : (j += 1) {
            if (fvals[j] < fvals[i]) {
                const tmp_f = fvals[i];
                fvals[i] = fvals[j];
                fvals[j] = tmp_f;
                const tmp_s = simplex[i];
                simplex[i] = simplex[j];
                simplex[j] = tmp_s;
            }
        }
    }
}

// ============================================================================
// Differential Evolution (Global Optimization)
// ============================================================================

pub fn differentialEvolution(
    allocator: Allocator,
    objective: ObjectiveFn,
    bounds: Bounds,
    options: DEOptions,
) !OptimResult {
    const n = bounds.lower.len;
    const pop_size = options.pop_size;

    var rng = std.Random.DefaultPrng.init(options.seed);
    const random = rng.random();

    // Initialize population
    var population = try allocator.alloc([]f64, pop_size);
    defer {
        for (population) |ind| {
            allocator.free(ind);
        }
        allocator.free(population);
    }

    var fitness = try allocator.alloc(f64, pop_size);
    defer allocator.free(fitness);

    for (0..pop_size) |i| {
        population[i] = try allocator.alloc(f64, n);
        for (0..n) |j| {
            population[i][j] = bounds.lower[j] + random.float(f64) * (bounds.upper[j] - bounds.lower[j]);
        }
        fitness[i] = objective(population[i]);
    }

    var trial = try allocator.alloc(f64, n);
    defer allocator.free(trial);

    var best_idx: usize = 0;
    for (fitness, 0..) |f, i| {
        if (f < fitness[best_idx]) best_idx = i;
    }

    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        var improved = false;

        for (0..pop_size) |i| {
            // Select 3 distinct random individuals (not i)
            var r1 = random.intRangeAtMost(usize, 0, pop_size - 1);
            while (r1 == i) r1 = random.intRangeAtMost(usize, 0, pop_size - 1);
            var r2 = random.intRangeAtMost(usize, 0, pop_size - 1);
            while (r2 == i or r2 == r1) r2 = random.intRangeAtMost(usize, 0, pop_size - 1);
            var r3 = random.intRangeAtMost(usize, 0, pop_size - 1);
            while (r3 == i or r3 == r1 or r3 == r2) r3 = random.intRangeAtMost(usize, 0, pop_size - 1);

            // Mutation and crossover
            const j_rand = random.intRangeAtMost(usize, 0, n - 1);
            for (0..n) |j| {
                if (random.float(f64) < options.crossover_prob or j == j_rand) {
                    trial[j] = population[r1][j] + options.mutation_factor * (population[r2][j] - population[r3][j]);
                    trial[j] = @max(bounds.lower[j], @min(bounds.upper[j], trial[j]));
                } else {
                    trial[j] = population[i][j];
                }
            }

            const trial_fitness = objective(trial);
            if (trial_fitness <= fitness[i]) {
                @memcpy(population[i], trial);
                fitness[i] = trial_fitness;
                improved = true;

                if (trial_fitness < fitness[best_idx]) {
                    best_idx = i;
                }
            }
        }

        if (!improved) {
            var max_f: f64 = fitness[0];
            var min_f: f64 = fitness[0];
            for (fitness) |f| {
                if (f > max_f) max_f = f;
                if (f < min_f) min_f = f;
            }
            if (max_f - min_f < options.tol) {
                converged = true;
                break;
            }
        }
    }

    var result_x = try allocator.alloc(f64, n);
    @memcpy(result_x, population[best_idx]);

    return OptimResult{
        .x = result_x,
        .fun = fitness[best_idx],
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

// ============================================================================
// Simulated Annealing
// ============================================================================

pub fn simulatedAnnealing(
    allocator: Allocator,
    objective: ObjectiveFn,
    x0: []const f64,
    options: SAOptions,
) !OptimResult {
    const n = x0.len;
    var rng = std.Random.DefaultPrng.init(options.seed);
    const random = rng.random();

    var x = try allocator.alloc(f64, n);
    @memcpy(x, x0);
    var fx = objective(x);

    var best_x = try allocator.alloc(f64, n);
    defer allocator.free(best_x);
    @memcpy(best_x, x);
    var best_fx = fx;

    var candidate = try allocator.alloc(f64, n);
    defer allocator.free(candidate);

    var temp = options.initial_temp;
    var iter: u32 = 0;
    var converged = false;

    while (iter < options.max_iter) : (iter += 1) {
        // Generate candidate
        for (0..n) |i| {
            candidate[i] = x[i] + options.step_size * (random.float(f64) * 2.0 - 1.0) * temp / options.initial_temp;
        }

        const fc = objective(candidate);
        const delta = fc - fx;

        if (delta < 0 or random.float(f64) < @exp(-delta / temp)) {
            @memcpy(x, candidate);
            fx = fc;

            if (fx < best_fx) {
                @memcpy(best_x, x);
                best_fx = fx;
            }
        }

        temp *= options.cooling_rate;

        if (temp < options.tol) {
            converged = true;
            break;
        }
    }

    @memcpy(x, best_x);

    return OptimResult{
        .x = x,
        .fun = best_fx,
        .iterations = iter,
        .converged = converged,
        .allocator = allocator,
    };
}

// ============================================================================
// Simplex LP Solver
// ============================================================================

pub fn simplexLP(
    allocator: Allocator,
    c: []const f64,
    a: []const []const f64,
    b: []const f64,
    max_iter: u32,
) !LPResult {
    const m = a.len; // constraints
    const n = c.len; // variables
    const total = n + m; // variables + slack

    // Build tableau
    const rows = m + 1;
    const cols = total + 1;
    var tableau = try allocator.alloc(f64, rows * cols);
    defer allocator.free(tableau);
    @memset(tableau, 0.0);

    // Fill constraint rows
    for (0..m) |i| {
        for (0..n) |j| {
            tableau[i * cols + j] = a[i][j];
        }
        tableau[i * cols + n + i] = 1.0; // slack variable
        tableau[i * cols + cols - 1] = b[i];
    }

    // Objective row (negate for maximization form, we minimize)
    for (0..n) |j| {
        tableau[m * cols + j] = c[j];
    }

    var basis = try allocator.alloc(usize, m);
    defer allocator.free(basis);
    for (0..m) |i| {
        basis[i] = n + i;
    }

    var iter: u32 = 0;
    var feasible = true;

    while (iter < max_iter) : (iter += 1) {
        // Find pivot column (most negative in objective row)
        var pivot_col: usize = 0;
        var min_val: f64 = tableau[m * cols];
        for (1..total) |j| {
            if (tableau[m * cols + j] < min_val) {
                min_val = tableau[m * cols + j];
                pivot_col = j;
            }
        }

        if (min_val >= -1e-10) break; // Optimal

        // Find pivot row (minimum ratio test)
        var pivot_row: ?usize = null;
        var min_ratio: f64 = math.inf(f64);
        for (0..m) |i| {
            const elem = tableau[i * cols + pivot_col];
            if (elem > 1e-10) {
                const ratio = tableau[i * cols + cols - 1] / elem;
                if (ratio < min_ratio) {
                    min_ratio = ratio;
                    pivot_row = i;
                }
            }
        }

        if (pivot_row == null) {
            feasible = false; // Unbounded
            break;
        }

        const pr = pivot_row.?;
        basis[pr] = pivot_col;

        // Pivot
        const pivot_elem = tableau[pr * cols + pivot_col];
        for (0..cols) |j| {
            tableau[pr * cols + j] /= pivot_elem;
        }

        for (0..rows) |i| {
            if (i == pr) continue;
            const factor = tableau[i * cols + pivot_col];
            for (0..cols) |j| {
                tableau[i * cols + j] -= factor * tableau[pr * cols + j];
            }
        }
    }

    var result_x = try allocator.alloc(f64, n);
    @memset(result_x, 0.0);
    for (0..m) |i| {
        if (basis[i] < n) {
            result_x[basis[i]] = tableau[i * cols + cols - 1];
        }
    }

    return LPResult{
        .x = result_x,
        .objective = tableau[m * cols + cols - 1],
        .feasible = feasible,
        .iterations = iter,
        .allocator = allocator,
    };
}
