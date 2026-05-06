//! Advanced statistical methods for HaLa: MCMC samplers, kernel density
//! estimation, bootstrap inference, Bayesian linear regression, and chain
//! diagnostics. Depends only on std and the sibling distributions module.

const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;
const sort = std.sort;

const dist = @import("distributions.zig");
const Xoshiro256 = dist.Xoshiro256;

// ============================================================================
// Constants
// ============================================================================

const pi: f64 = math.pi;
const sqrt_2pi: f64 = 2.5066282746310002;

// ============================================================================
// Metropolis-Hastings Sampler
// ============================================================================

/// Configuration for the Metropolis-Hastings sampler.
pub const MHConfig = struct {
    /// Number of initial samples to discard.
    burn_in: usize = 1000,
    /// Keep every nth sample after burn-in.
    thin: usize = 1,
    /// Standard deviation of the Gaussian proposal distribution.
    proposal_sd: f64 = 1.0,
};

/// Run the Metropolis-Hastings algorithm to sample from a target distribution
/// specified by its log-density function `logDensity`.
///
/// Returns a chain of `n_samples` values (after burn-in and thinning).
pub fn metropolisHastings(
    comptime logDensity: fn (f64) f64,
    n_samples: usize,
    initial: f64,
    config: MHConfig,
    rng: *Xoshiro256,
    allocator: Allocator,
) ![]f64 {
    const total_iters = config.burn_in + n_samples * config.thin;
    var chain = try allocator.alloc(f64, n_samples);
    errdefer allocator.free(chain);

    var current = initial;
    var current_log_p = logDensity(current);
    var sample_idx: usize = 0;

    for (0..total_iters) |i| {
        // Propose from Gaussian centered at current
        const proposal = current + config.proposal_sd * rng.normal();
        const proposal_log_p = logDensity(proposal);

        // Accept/reject using log-ratio
        const log_alpha = proposal_log_p - current_log_p;
        const u = rng.uniform();
        if (@log(u) < log_alpha) {
            current = proposal;
            current_log_p = proposal_log_p;
        }

        // Record sample after burn-in, respecting thinning
        if (i >= config.burn_in) {
            const post_burn = i - config.burn_in;
            if (post_burn % config.thin == 0) {
                if (sample_idx < n_samples) {
                    chain[sample_idx] = current;
                    sample_idx += 1;
                }
            }
        }
    }
    return chain;
}

// ============================================================================
// Hamiltonian Monte Carlo (HMC)
// ============================================================================

/// Configuration for the HMC sampler.
pub const HMCConfig = struct {
    /// Number of initial samples to discard.
    burn_in: usize = 500,
    /// Leapfrog step size (epsilon).
    step_size: f64 = 0.01,
    /// Number of leapfrog steps per proposal.
    n_leapfrog: usize = 20,
};

/// Run Hamiltonian Monte Carlo for a 1-D target distribution.
///
/// `logDensity` is the log of the (unnormalized) target density.
/// `gradLogDensity` is the gradient (derivative) of the log-density.
pub fn hmc(
    comptime logDensity: fn (f64) f64,
    comptime gradLogDensity: fn (f64) f64,
    n_samples: usize,
    initial: f64,
    config: HMCConfig,
    rng: *Xoshiro256,
    allocator: Allocator,
) ![]f64 {
    const total_iters = config.burn_in + n_samples;
    var chain = try allocator.alloc(f64, n_samples);
    errdefer allocator.free(chain);

    var current_q = initial;
    var sample_idx: usize = 0;

    for (0..total_iters) |i| {
        // Sample momentum from standard normal
        var p = rng.normal();
        const current_p = p;

        var q = current_q;

        // Leapfrog integration
        // Half step for momentum
        p += 0.5 * config.step_size * gradLogDensity(q);

        // Full steps
        for (0..config.n_leapfrog - 1) |_| {
            q += config.step_size * p;
            p += config.step_size * gradLogDensity(q);
        }

        // Final full step for position, half step for momentum
        q += config.step_size * p;
        p += 0.5 * config.step_size * gradLogDensity(q);

        // Negate momentum for reversibility (not strictly needed for accept/reject)
        p = -p;

        // Hamiltonian: H = -logDensity(q) + 0.5*p^2  (kinetic energy)
        const current_H = -logDensity(current_q) + 0.5 * current_p * current_p;
        const proposed_H = -logDensity(q) + 0.5 * p * p;

        // Metropolis correction
        const log_alpha = current_H - proposed_H;
        if (@log(rng.uniform()) < log_alpha) {
            current_q = q;
        }

        if (i >= config.burn_in) {
            if (sample_idx < n_samples) {
                chain[sample_idx] = current_q;
                sample_idx += 1;
            }
        }
    }
    return chain;
}

// ============================================================================
// Gibbs Sampler (2-D)
// ============================================================================

/// A 2-D sample point.
pub const Point2D = struct {
    x: f64,
    y: f64,
};

/// Run a 2-D Gibbs sampler that alternately samples x|y and y|x.
///
/// `sampleXGivenY` draws x ~ p(x | y) and `sampleYGivenX` draws y ~ p(y | x).
pub fn gibbsSampler2D(
    comptime sampleXGivenY: fn (f64, *Xoshiro256) f64,
    comptime sampleYGivenX: fn (f64, *Xoshiro256) f64,
    n_samples: usize,
    burn_in: usize,
    initial: Point2D,
    rng: *Xoshiro256,
    allocator: Allocator,
) ![]Point2D {
    const total = burn_in + n_samples;
    var chain = try allocator.alloc(Point2D, n_samples);
    errdefer allocator.free(chain);

    var x = initial.x;
    var y = initial.y;
    var idx: usize = 0;

    for (0..total) |i| {
        x = sampleXGivenY(y, rng);
        y = sampleYGivenX(x, rng);

        if (i >= burn_in) {
            if (idx < n_samples) {
                chain[idx] = .{ .x = x, .y = y };
                idx += 1;
            }
        }
    }
    return chain;
}

// ============================================================================
// Kernel Density Estimation (KDE)
// ============================================================================

/// Gaussian kernel: K(u) = (1/sqrt(2*pi)) * exp(-0.5 * u^2).
fn gaussianKernel(u: f64) f64 {
    return @exp(-0.5 * u * u) / sqrt_2pi;
}

/// Silverman's rule of thumb for bandwidth selection.
/// h = 0.9 * min(std, IQR/1.34) * n^(-1/5)
pub fn silvermanBandwidth(data: []const f64, allocator: Allocator) !f64 {
    const n = @as(f64, @floatFromInt(data.len));
    const sd = dist.stddevDdof(data, 1);

    // Compute IQR
    const q75 = try dist.percentile(data, 75.0, allocator);
    const q25 = try dist.percentile(data, 25.0, allocator);
    const iqr = q75 - q25;

    const spread = @min(sd, iqr / 1.34);
    // Guard against zero spread
    const effective_spread = if (spread > 0.0) spread else sd;
    return 0.9 * effective_spread * math.pow(f64, n, -0.2);
}

/// Evaluate the kernel density estimate at a set of query points.
///
/// Returns an array of density values, one per query point.
pub fn kde(
    data: []const f64,
    query_points: []const f64,
    bandwidth: f64,
    allocator: Allocator,
) ![]f64 {
    var result = try allocator.alloc(f64, query_points.len);
    errdefer allocator.free(result);

    const n = @as(f64, @floatFromInt(data.len));
    const inv_nh = 1.0 / (n * bandwidth);

    for (query_points, 0..) |qp, qi| {
        var sum: f64 = 0.0;
        for (data) |xi| {
            sum += gaussianKernel((qp - xi) / bandwidth);
        }
        result[qi] = sum * inv_nh;
    }
    return result;
}

// ============================================================================
// Bootstrap
// ============================================================================

/// Result of a bootstrap confidence interval estimation.
pub const BootstrapCI = struct {
    /// Point estimate (mean of bootstrap statistics).
    estimate: f64,
    /// Lower bound of the confidence interval.
    lower: f64,
    /// Upper bound of the confidence interval.
    upper: f64,
};

/// Non-parametric bootstrap for confidence intervals using the percentile method.
///
/// `statistic` is a comptime function that computes the statistic of interest
/// from a data slice. `n_resamples` bootstrap replicates are drawn.
/// `alpha` is the significance level (e.g. 0.05 for a 95% CI).
pub fn bootstrap(
    comptime statistic: fn ([]const f64) f64,
    data: []const f64,
    n_resamples: usize,
    alpha: f64,
    rng: *Xoshiro256,
    allocator: Allocator,
) !BootstrapCI {
    var boot_stats = try allocator.alloc(f64, n_resamples);
    defer allocator.free(boot_stats);

    var resample_buf = try allocator.alloc(f64, data.len);
    defer allocator.free(resample_buf);

    for (0..n_resamples) |b| {
        // Resample with replacement
        for (0..data.len) |j| {
            const idx = rng.next() % @as(u64, @intCast(data.len));
            resample_buf[j] = data[@as(usize, @intCast(idx))];
        }
        boot_stats[b] = statistic(resample_buf);
    }

    // Sort bootstrap statistics for percentile method
    sort.pdq(f64, boot_stats, {}, comptime sort.asc(f64));

    // Percentile CI
    const lower_pct = alpha / 2.0 * 100.0;
    const upper_pct = (1.0 - alpha / 2.0) * 100.0;
    const lower = try dist.percentile(boot_stats, lower_pct, allocator);
    const upper = try dist.percentile(boot_stats, upper_pct, allocator);

    // Point estimate: mean of bootstrap distribution
    const estimate = dist.mean(boot_stats);

    return .{ .estimate = estimate, .lower = lower, .upper = upper };
}

// ============================================================================
// Bayesian Linear Regression
// ============================================================================

/// Result of Bayesian linear regression with conjugate Normal-InverseGamma prior.
///
/// Model: y = X * beta + epsilon, epsilon ~ N(0, sigma^2)
/// Prior: beta | sigma^2 ~ N(mu_0, sigma^2 * V_0)
///        sigma^2 ~ InvGamma(a_0, b_0)
/// Posterior: beta | sigma^2, data ~ N(mu_n, sigma^2 * V_n)
///            sigma^2 | data ~ InvGamma(a_n, b_n)
pub const BayesLinRegResult = struct {
    /// Posterior mean of coefficients (length p).
    posterior_mean: []f64,
    /// Posterior covariance diagonal of coefficients (length p).
    /// (Scaled by posterior mean of sigma^2 = b_n / a_n.)
    posterior_var: []f64,
    /// Posterior shape parameter a_n.
    a_n: f64,
    /// Posterior scale parameter b_n.
    b_n: f64,

    pub fn deinit(self: *BayesLinRegResult, allocator: Allocator) void {
        allocator.free(self.posterior_mean);
        allocator.free(self.posterior_var);
    }
};

/// Bayesian linear regression for simple linear model y = a + b*x.
///
/// Uses a conjugate Normal-InverseGamma prior with diffuse defaults.
/// `x` and `y` are the predictor and response arrays.
/// Returns posterior parameters for intercept (index 0) and slope (index 1).
pub fn bayesLinReg(
    x: []const f64,
    y: []const f64,
    allocator: Allocator,
) !BayesLinRegResult {
    const n = @min(x.len, y.len);
    const nf = @as(f64, @floatFromInt(n));

    // Design matrix X is [1, x_i] for each observation.
    // We work with the normal equations directly: X'X and X'y.
    // p = 2 (intercept + slope)
    const p: usize = 2;

    // Compute X'X (2x2 symmetric) and X'y (2x1)
    var xtx: [4]f64 = .{ 0, 0, 0, 0 }; // row-major 2x2
    var xty: [2]f64 = .{ 0, 0 };

    for (0..n) |i| {
        xtx[0] += 1.0; // 1*1
        xtx[1] += x[i]; // 1*x_i
        xtx[2] += x[i]; // x_i*1
        xtx[3] += x[i] * x[i]; // x_i*x_i
        xty[0] += y[i]; // 1*y_i
        xty[1] += x[i] * y[i]; // x_i*y_i
    }

    // Prior: diffuse prior with V_0^{-1} = lambda * I, lambda small
    const lambda: f64 = 1e-6;
    const a_0: f64 = 1e-3; // prior shape
    const b_0: f64 = 1e-3; // prior scale

    // Posterior precision: V_n^{-1} = X'X + lambda * I
    var vn_inv: [4]f64 = .{
        xtx[0] + lambda, xtx[1],
        xtx[2],          xtx[3] + lambda,
    };

    // Invert 2x2 matrix: V_n = (1/det) * [[d, -b], [-c, a]]
    const det = vn_inv[0] * vn_inv[3] - vn_inv[1] * vn_inv[2];
    var vn: [4]f64 = .{
        vn_inv[3] / det,  -vn_inv[1] / det,
        -vn_inv[2] / det, vn_inv[0] / det,
    };

    // Posterior mean: mu_n = V_n * (X'y + lambda * mu_0)
    // With mu_0 = 0 (diffuse prior): mu_n = V_n * X'y
    var mu_n: [2]f64 = .{
        vn[0] * xty[0] + vn[1] * xty[1],
        vn[2] * xty[0] + vn[3] * xty[1],
    };

    // Posterior parameters for sigma^2
    const a_n = a_0 + nf / 2.0;

    // b_n = b_0 + 0.5 * (y'y - mu_n' * V_n^{-1} * mu_n)
    var yty: f64 = 0.0;
    for (0..n) |i| yty += y[i] * y[i];

    const mu_vn_inv_mu = mu_n[0] * (vn_inv[0] * mu_n[0] + vn_inv[1] * mu_n[1]) +
        mu_n[1] * (vn_inv[2] * mu_n[0] + vn_inv[3] * mu_n[1]);
    const b_n = b_0 + 0.5 * (yty - mu_vn_inv_mu);

    // Posterior variance of beta (marginalizing sigma^2):
    // Var(beta) = (b_n / a_n) * V_n
    const sigma2_est = b_n / a_n;

    var post_mean = try allocator.alloc(f64, p);
    errdefer allocator.free(post_mean);
    var post_var = try allocator.alloc(f64, p);
    errdefer allocator.free(post_var);

    post_mean[0] = mu_n[0];
    post_mean[1] = mu_n[1];
    post_var[0] = sigma2_est * vn[0];
    post_var[1] = sigma2_est * vn[3];

    _ = vn_inv;
    _ = vn;

    return .{
        .posterior_mean = post_mean,
        .posterior_var = post_var,
        .a_n = a_n,
        .b_n = b_n,
    };
}

/// Compute the predictive mean for new x values given Bayesian linear regression result.
pub fn bayesPredictMean(
    result: BayesLinRegResult,
    x_new: []const f64,
    allocator: Allocator,
) ![]f64 {
    var predictions = try allocator.alloc(f64, x_new.len);
    errdefer allocator.free(predictions);
    for (x_new, 0..) |xi, i| {
        predictions[i] = result.posterior_mean[0] + result.posterior_mean[1] * xi;
    }
    return predictions;
}

// ============================================================================
// Markov Chain Diagnostics
// ============================================================================

/// Compute the autocorrelation function of a chain up to `max_lag` lags.
pub fn autocorrelation(
    chain: []const f64,
    max_lag: usize,
    allocator: Allocator,
) ![]f64 {
    const n = chain.len;
    const effective_max = @min(max_lag, n - 1);
    var acf = try allocator.alloc(f64, effective_max + 1);
    errdefer allocator.free(acf);

    const mu = dist.mean(chain);
    var var_sum: f64 = 0.0;
    for (chain) |v| {
        const d = v - mu;
        var_sum += d * d;
    }

    if (var_sum == 0.0) {
        for (acf) |*v| v.* = 0.0;
        acf[0] = 1.0;
        return acf;
    }

    for (0..effective_max + 1) |lag| {
        var cov_sum: f64 = 0.0;
        for (0..n - lag) |i| {
            cov_sum += (chain[i] - mu) * (chain[i + lag] - mu);
        }
        acf[lag] = cov_sum / var_sum;
    }
    return acf;
}

/// Estimate the effective sample size (ESS) of a chain using the initial
/// positive sequence estimator.
pub fn effectiveSampleSize(
    chain: []const f64,
    allocator: Allocator,
) !f64 {
    const n = chain.len;
    if (n < 4) return @as(f64, @floatFromInt(n));

    const max_lag = n / 2;
    const acf = try autocorrelation(chain, max_lag, allocator);
    defer allocator.free(acf);

    // Sum consecutive pairs of autocorrelations; stop when sum goes negative
    // (Geyer's initial positive sequence estimator).
    var tau: f64 = 1.0; // starts at rho(0) = 1
    var lag: usize = 1;
    while (lag + 1 < acf.len) {
        const pair_sum = acf[lag] + acf[lag + 1];
        if (pair_sum <= 0.0) break;
        tau += 2.0 * pair_sum;
        lag += 2;
    }

    const nf = @as(f64, @floatFromInt(n));
    return nf / tau;
}

/// Compute the Gelman-Rubin R-hat diagnostic for multiple chains.
///
/// Values close to 1.0 indicate convergence. Typically R-hat < 1.1 is
/// considered acceptable.
pub fn gelmanRubinRhat(
    chains: []const []const f64,
) f64 {
    const m = chains.len;
    if (m < 2) return 1.0;

    // All chains must have the same length; use the minimum.
    var min_n: usize = chains[0].len;
    for (chains[1..]) |c| {
        if (c.len < min_n) min_n = c.len;
    }
    const n = min_n;
    const nf = @as(f64, @floatFromInt(n));
    const mf = @as(f64, @floatFromInt(m));

    // Chain means and overall mean
    var chain_means_sum: f64 = 0.0;
    var W: f64 = 0.0; // within-chain variance

    // First pass: compute chain means
    var grand_mean: f64 = 0.0;
    for (chains) |chain| {
        var s: f64 = 0.0;
        for (chain[0..n]) |v| s += v;
        grand_mean += s;
    }
    grand_mean /= (nf * mf);

    // Second pass: compute B and W
    var B: f64 = 0.0;
    for (chains) |chain| {
        const cm = dist.mean(chain[0..n]);
        const d = cm - grand_mean;
        B += d * d;

        var s2: f64 = 0.0;
        for (chain[0..n]) |v| {
            const dv = v - cm;
            s2 += dv * dv;
        }
        W += s2 / (nf - 1.0);
    }
    B = B * nf / (mf - 1.0);
    W /= mf;

    // Pooled variance estimate
    const var_hat = (1.0 - 1.0 / nf) * W + B / nf;

    if (W == 0.0) return 1.0;
    return @sqrt(var_hat / W);
}

// ============================================================================
// Tests
// ============================================================================

test "metropolis-hastings samples from standard normal" {
    // Target: standard normal, log-density = -0.5 * x^2 (up to constant)
    const logNormal = struct {
        fn f(x: f64) f64 {
            return -0.5 * x * x;
        }
    }.f;

    var rng = Xoshiro256.init(12345);
    const allocator = std.testing.allocator;

    const samples = try metropolisHastings(
        logNormal,
        5000,
        0.0,
        .{ .burn_in = 2000, .thin = 2, .proposal_sd = 1.5 },
        &rng,
        allocator,
    );
    defer allocator.free(samples);

    // Check that the sample mean is close to 0
    const sample_mean = dist.mean(samples);
    try std.testing.expect(@abs(sample_mean) < 0.15);

    // Check that the sample std dev is close to 1
    const sample_sd = dist.stddevDdof(samples, 1);
    try std.testing.expect(@abs(sample_sd - 1.0) < 0.2);
}

test "kde evaluates correctly" {
    const allocator = std.testing.allocator;

    // Simple dataset
    const data = [_]f64{ -1.0, 0.0, 0.0, 0.0, 1.0 };
    const queries = [_]f64{ 0.0, -1.0, 1.0 };
    const bw: f64 = 0.5;

    const densities = try kde(&data, &queries, bw, allocator);
    defer allocator.free(densities);

    // Density at 0 should be the highest (mode of the data)
    try std.testing.expect(densities[0] > densities[1]);
    try std.testing.expect(densities[0] > densities[2]);

    // Density should be positive everywhere
    for (densities) |d| {
        try std.testing.expect(d > 0.0);
    }
}

test "silverman bandwidth is positive" {
    const allocator = std.testing.allocator;
    const data = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0 };
    const bw = try silvermanBandwidth(&data, allocator);
    try std.testing.expect(bw > 0.0);
}

test "bootstrap CI for mean" {
    const allocator = std.testing.allocator;

    const data = [_]f64{ 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0 };
    var rng = Xoshiro256.init(99);

    const meanFn = struct {
        fn f(d: []const f64) f64 {
            return dist.mean(d);
        }
    }.f;

    const ci = try bootstrap(meanFn, &data, 2000, 0.05, &rng, allocator);

    // True mean is 6.5
    // CI should contain the true mean
    try std.testing.expect(ci.lower < 6.5);
    try std.testing.expect(ci.upper > 6.5);
    // Estimate should be close to 6.5
    try std.testing.expect(@abs(ci.estimate - 6.5) < 1.0);
}

test "autocorrelation at lag 0 is 1" {
    const allocator = std.testing.allocator;
    const data = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };
    const acf = try autocorrelation(&data, 3, allocator);
    defer allocator.free(acf);

    try std.testing.expectApproxEqAbs(@as(f64, 1.0), acf[0], 1e-10);
}

test "gelman-rubin rhat for identical chains" {
    // Two identical chains should give R-hat very close to 1.0
    const chain1 = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0 };
    const chain2 = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0 };
    const chains = [_][]const f64{ &chain1, &chain2 };

    const rhat = gelmanRubinRhat(&chains);
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), rhat, 0.01);
}

test "effective sample size" {
    const allocator = std.testing.allocator;

    // Independent samples should have ESS close to n
    var rng = Xoshiro256.init(777);
    var samples: [200]f64 = undefined;
    for (&samples) |*s| s.* = rng.normal();

    const ess = try effectiveSampleSize(&samples, allocator);
    // ESS should be a reasonable fraction of n for independent samples
    try std.testing.expect(ess > 50.0);
}
