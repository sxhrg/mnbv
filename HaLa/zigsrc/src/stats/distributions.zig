//! Statistical distributions, special functions, descriptive statistics,
//! and hypothesis tests for HaLa. Self-contained; only depends on std.
//!
//! Implements: Xoshiro256** PRNG, error/gamma/beta special functions,
//! 10 distribution families (pdf/cdf/ppf/sample), descriptive stats,
//! and common hypothesis tests (t-test, chi-squared, ANOVA).

const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;
const sort = std.sort;

// ============================================================================
// Constants
// ============================================================================

const pi: f64 = math.pi;
const sqrt2: f64 = math.sqrt2;
const sqrt_2pi: f64 = 2.5066282746310002; // sqrt(2*pi)
const ln_sqrt_2pi: f64 = 0.9189385332046727; // 0.5 * ln(2*pi)

// ============================================================================
// Xoshiro256** PRNG
// ============================================================================

pub const Xoshiro256 = struct {
    state: [4]u64,

    pub fn init(seed: u64) Xoshiro256 {
        var s = seed;
        var st: [4]u64 = undefined;
        for (&st) |*v| {
            s = splitmix(s);
            v.* = s;
        }
        return Xoshiro256{ .state = st };
    }

    fn splitmix(s: u64) u64 {
        var z = s +% 0x9e3779b97f4a7c15;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    fn rotl(x: u64, comptime k: u6) u64 {
        return (x << k) | (x >> (@as(u6, 64) - k));
    }

    pub fn next(self: *Xoshiro256) u64 {
        const result = rotl(self.state[1] *% 5, 7) *% 9;
        const t = self.state[1] << 17;
        self.state[2] ^= self.state[0];
        self.state[3] ^= self.state[1];
        self.state[1] ^= self.state[2];
        self.state[0] ^= self.state[3];
        self.state[2] ^= t;
        self.state[3] = rotl(self.state[3], 45);
        return result;
    }

    /// Returns a uniform f64 in [0, 1).
    pub fn uniform(self: *Xoshiro256) f64 {
        const v = self.next();
        // Use top 53 bits for double precision
        return @as(f64, @floatFromInt(v >> 11)) * (1.0 / 9007199254740992.0);
    }

    /// Returns a standard normal sample via Box-Muller.
    pub fn normal(self: *Xoshiro256) f64 {
        return self.normalPair()[0];
    }

    /// Returns two independent standard normal samples (Box-Muller).
    pub fn normalPair(self: *Xoshiro256) [2]f64 {
        var u1 = self.uniform();
        while (u1 == 0.0) u1 = self.uniform();
        const u2 = self.uniform();
        const r = @sqrt(-2.0 * @log(u1));
        const theta = 2.0 * pi * u2;
        return .{ r * @cos(theta), r * @sin(theta) };
    }
};

// ============================================================================
// Special Functions
// ============================================================================

/// Error function using Abramowitz & Stegun approximation (max error ~1.5e-7).
pub fn erf(x: f64) f64 {
    const a1: f64 = 0.254829592;
    const a2: f64 = -0.284496736;
    const a3: f64 = 1.421413741;
    const a4: f64 = -1.453152027;
    const a5: f64 = 1.061405429;
    const p_coeff: f64 = 0.3275911;

    const sign: f64 = if (x < 0) -1.0 else 1.0;
    const ax = @abs(x);
    const t = 1.0 / (1.0 + p_coeff * ax);
    const t2 = t * t;
    const t3 = t2 * t;
    const t4 = t3 * t;
    const t5 = t4 * t;
    const y = 1.0 - (a1 * t + a2 * t2 + a3 * t3 + a4 * t4 + a5 * t5) * @exp(-ax * ax);
    return sign * y;
}

/// Complementary error function: erfc(x) = 1 - erf(x).
pub fn erfc(x: f64) f64 {
    return 1.0 - erf(x);
}

/// Log-gamma via Lanczos approximation (g=7, n=9).
pub fn lgamma(x: f64) f64 {
    const coeffs = [9]f64{
        0.99999999999980993,
        676.5203681218851,
        -1259.1392167224028,
        771.32342877765313,
        -176.61502916214059,
        12.507343278686905,
        -0.13857109526572012,
        9.9843695780195716e-6,
        1.5056327351493116e-7,
    };
    if (x < 0.5) {
        // Reflection formula
        return @log(pi / @sin(pi * x)) - lgamma(1.0 - x);
    }
    const z = x - 1.0;
    var ag = coeffs[0];
    for (1..9) |i| {
        ag += coeffs[i] / (z + @as(f64, @floatFromInt(i)));
    }
    const t = z + 7.5; // g + 0.5
    return ln_sqrt_2pi + (z + 0.5) * @log(t) - t + @log(ag);
}

/// Gamma function.
pub fn gamma(x: f64) f64 {
    return @exp(lgamma(x));
}

/// Beta function: B(a,b) = Gamma(a)*Gamma(b)/Gamma(a+b).
pub fn betaFunc(a: f64, b: f64) f64 {
    return @exp(lgamma(a) + lgamma(b) - lgamma(a + b));
}

/// Regularized incomplete beta function I_x(a,b) via continued fraction (Lentz).
pub fn incBeta(x: f64, a: f64, b: f64) f64 {
    if (x <= 0.0) return 0.0;
    if (x >= 1.0) return 1.0;

    // Use symmetry relation for better convergence
    if (x > (a + 1.0) / (a + b + 2.0)) {
        return 1.0 - incBeta(1.0 - x, b, a);
    }

    const lbeta = lgamma(a) + lgamma(b) - lgamma(a + b);
    const front = @exp(@log(x) * a + @log(1.0 - x) * b - lbeta) / a;

    // Lentz continued fraction
    var f: f64 = 1.0;
    var c: f64 = 1.0;
    var d: f64 = 1.0 - (a + b) * x / (a + 1.0);
    if (@abs(d) < 1e-30) d = 1e-30;
    d = 1.0 / d;
    f = d;

    for (1..201) |i| {
        const m = @as(f64, @floatFromInt(i));
        // Even step
        var numerator = m * (b - m) * x / ((a + 2.0 * m - 1.0) * (a + 2.0 * m));
        d = 1.0 + numerator / d;
        if (@abs(d) < 1e-30) d = 1e-30;
        d = 1.0 / d;
        c = 1.0 + numerator / c;
        if (@abs(c) < 1e-30) c = 1e-30;
        f *= c * d;

        // Odd step
        numerator = -(a + m) * (a + b + m) * x / ((a + 2.0 * m) * (a + 2.0 * m + 1.0));
        d = 1.0 + numerator / d;
        if (@abs(d) < 1e-30) d = 1e-30;
        d = 1.0 / d;
        c = 1.0 + numerator / c;
        if (@abs(c) < 1e-30) c = 1e-30;
        const delta = c * d;
        f *= delta;

        if (@abs(delta - 1.0) < 1e-12) break;
    }
    return front * f;
}

/// Regularized lower incomplete gamma: P(a,x) = gamma(a,x)/Gamma(a).
/// Uses series expansion for x < a+1, continued fraction otherwise.
pub fn incGamma(a: f64, x: f64) f64 {
    if (x <= 0.0) return 0.0;
    if (x < a + 1.0) {
        return incGammaSeries(a, x);
    } else {
        return 1.0 - incGammaCF(a, x);
    }
}

fn incGammaSeries(a: f64, x: f64) f64 {
    var ap = a;
    var sum: f64 = 1.0 / a;
    var del: f64 = 1.0 / a;
    for (0..300) |_| {
        ap += 1.0;
        del *= x / ap;
        sum += del;
        if (@abs(del) < @abs(sum) * 1e-14) break;
    }
    return sum * @exp(-x + a * @log(x) - lgamma(a));
}

fn incGammaCF(a: f64, x: f64) f64 {
    var b_cf: f64 = x + 1.0 - a;
    var c: f64 = 1.0 / 1e-30;
    var d: f64 = 1.0 / b_cf;
    var h: f64 = d;
    for (1..300) |i| {
        const an = -@as(f64, @floatFromInt(i)) * (@as(f64, @floatFromInt(i)) - a);
        b_cf += 2.0;
        d = an * d + b_cf;
        if (@abs(d) < 1e-30) d = 1e-30;
        c = b_cf + an / c;
        if (@abs(c) < 1e-30) c = 1e-30;
        d = 1.0 / d;
        const del = d * c;
        h *= del;
        if (@abs(del - 1.0) < 1e-14) break;
    }
    return h * @exp(-x + a * @log(x) - lgamma(a));
}

// ============================================================================
// Distribution Functions
// ============================================================================

// ---- Normal Distribution ---------------------------------------------------

/// Standard normal PDF.
pub fn normalPdf(x: f64, mu: f64, sigma: f64) f64 {
    const z = (x - mu) / sigma;
    return @exp(-0.5 * z * z) / (sigma * sqrt_2pi);
}

/// Normal CDF via erf.
pub fn normalCdf(x: f64, mu: f64, sigma: f64) f64 {
    return 0.5 * (1.0 + erf((x - mu) / (sigma * sqrt2)));
}

/// Normal quantile (inverse CDF) via rational approximation (Beasley-Springer-Moro).
pub fn normalPpf(p: f64, mu: f64, sigma: f64) f64 {
    const z = stdNormalPpf(p);
    return mu + sigma * z;
}

fn stdNormalPpf(p: f64) f64 {
    if (p <= 0.0) return -math.inf(f64);
    if (p >= 1.0) return math.inf(f64);
    if (p == 0.5) return 0.0;

    // Rational approximation
    if (p < 0.5) {
        return -rationalApproxPpf(p);
    } else {
        return rationalApproxPpf(1.0 - p);
    }
}

fn rationalApproxPpf(p: f64) f64 {
    // Peter Acklam's approximation
    const a = [_]f64{
        -3.969683028665376e+01, 2.209460984245205e+02,
        -2.759285104469687e+02, 1.383577518672690e+02,
        -3.066479806614716e+01, 2.506628277459239e+00,
    };
    const b = [_]f64{
        -5.447609879822406e+01, 1.615858368580409e+02,
        -1.556989798598866e+02, 6.680131188771972e+01,
        -1.328068155288572e+01,
    };
    const c = [_]f64{
        -7.784894002430293e-03, -3.223964580411365e-01,
        -2.400758277161838e+00, -2.549732539343734e+00,
        4.374664141464968e+00,  2.938163982698783e+00,
    };
    const d = [_]f64{
        7.784695709041462e-03, 3.224671290700398e-01,
        2.445134137142996e+00, 3.754408661907416e+00,
    };

    const p_low: f64 = 0.02425;
    if (p < p_low) {
        // Rational approx for lower region
        const q = @sqrt(-2.0 * @log(p));
        return (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
            ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    }
    // Central region
    const q = p - 0.5;
    const r = q * q;
    return (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
        (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
}

/// Sample from Normal(mu, sigma).
pub fn normalSample(rng: *Xoshiro256, mu: f64, sigma: f64) f64 {
    return mu + sigma * rng.normal();
}

// ---- Student-t Distribution ------------------------------------------------

/// Student-t PDF with df degrees of freedom.
pub fn studentPdf(x: f64, df: f64) f64 {
    const half_df = df / 2.0;
    const coeff = @exp(lgamma((df + 1.0) / 2.0) - lgamma(half_df)) / @sqrt(df * pi);
    return coeff * math.pow(f64, 1.0 + x * x / df, -(df + 1.0) / 2.0);
}

/// Student-t CDF using regularized incomplete beta.
pub fn studentCdf(x: f64, df: f64) f64 {
    const xt = df / (df + x * x);
    const ib = incBeta(xt, df / 2.0, 0.5);
    if (x >= 0) {
        return 1.0 - 0.5 * ib;
    } else {
        return 0.5 * ib;
    }
}

/// Student-t quantile via bisection on CDF.
pub fn studentPpf(p: f64, df: f64) f64 {
    if (p <= 0.0) return -math.inf(f64);
    if (p >= 1.0) return math.inf(f64);
    // Newton-bisection hybrid
    var lo: f64 = -1000.0;
    var hi: f64 = 1000.0;
    for (0..100) |_| {
        const mid = 0.5 * (lo + hi);
        if (studentCdf(mid, df) < p) {
            lo = mid;
        } else {
            hi = mid;
        }
        if (hi - lo < 1e-12) break;
    }
    return 0.5 * (lo + hi);
}

// ---- Chi-Squared Distribution ----------------------------------------------

/// Chi-squared PDF with k degrees of freedom.
pub fn chi2Pdf(x: f64, k: f64) f64 {
    if (x <= 0.0) return 0.0;
    const half_k = k / 2.0;
    return @exp((half_k - 1.0) * @log(x) - x / 2.0 - half_k * @log(2.0) - lgamma(half_k));
}

/// Chi-squared CDF.
pub fn chi2Cdf(x: f64, k: f64) f64 {
    if (x <= 0.0) return 0.0;
    return incGamma(k / 2.0, x / 2.0);
}

// ---- F-Distribution --------------------------------------------------------

/// F-distribution PDF with (d1, d2) degrees of freedom.
pub fn fPdf(x: f64, d1: f64, d2: f64) f64 {
    if (x <= 0.0) return 0.0;
    const half_d1 = d1 / 2.0;
    const half_d2 = d2 / 2.0;
    const num = math.pow(f64, d1 * x, half_d1) * math.pow(f64, d2, half_d2);
    const den = math.pow(f64, d1 * x + d2, half_d1 + half_d2) * x * betaFunc(half_d1, half_d2);
    return num / den;
}

/// F-distribution CDF.
pub fn fCdf(x: f64, d1: f64, d2: f64) f64 {
    if (x <= 0.0) return 0.0;
    return incBeta(d1 * x / (d1 * x + d2), d1 / 2.0, d2 / 2.0);
}

// ---- Exponential Distribution ----------------------------------------------

/// Exponential PDF with rate lambda.
pub fn expPdf(x: f64, lambda: f64) f64 {
    if (x < 0.0) return 0.0;
    return lambda * @exp(-lambda * x);
}

/// Exponential CDF.
pub fn expCdf(x: f64, lambda: f64) f64 {
    if (x < 0.0) return 0.0;
    return 1.0 - @exp(-lambda * x);
}

/// Exponential quantile.
pub fn expPpf(p: f64, lambda: f64) f64 {
    return -@log(1.0 - p) / lambda;
}

/// Sample from Exponential(lambda).
pub fn expSample(rng: *Xoshiro256, lambda: f64) f64 {
    var u = rng.uniform();
    while (u == 0.0) u = rng.uniform();
    return -@log(u) / lambda;
}

// ---- Uniform Distribution --------------------------------------------------

/// Uniform PDF on [a, b].
pub fn uniformPdf(x: f64, a: f64, b: f64) f64 {
    if (x < a or x > b) return 0.0;
    return 1.0 / (b - a);
}

/// Uniform CDF on [a, b].
pub fn uniformCdf(x: f64, a: f64, b: f64) f64 {
    if (x < a) return 0.0;
    if (x > b) return 1.0;
    return (x - a) / (b - a);
}

/// Sample from Uniform(a, b).
pub fn uniformSample(rng: *Xoshiro256, a: f64, b: f64) f64 {
    return a + (b - a) * rng.uniform();
}

// ---- Poisson Distribution --------------------------------------------------

/// Poisson PMF: P(X=k) for Poisson(lambda).
pub fn poissonPmf(k: u64, lambda: f64) f64 {
    const kf = @as(f64, @floatFromInt(k));
    return @exp(kf * @log(lambda) - lambda - lgamma(kf + 1.0));
}

/// Poisson CDF: P(X <= k).
pub fn poissonCdf(k: u64, lambda: f64) f64 {
    // P(X<=k) = 1 - P(a=k+1, x=lambda) = 1 - incGamma(k+1, lambda)
    return 1.0 - incGamma(@as(f64, @floatFromInt(k + 1)), lambda);
}

// ---- Binomial Distribution -------------------------------------------------

/// Binomial PMF: P(X=k) for Binomial(n, p).
pub fn binomialPmf(k: u64, n: u64, p: f64) f64 {
    const kf = @as(f64, @floatFromInt(k));
    const nf = @as(f64, @floatFromInt(n));
    const log_coeff = lgamma(nf + 1.0) - lgamma(kf + 1.0) - lgamma(nf - kf + 1.0);
    return @exp(log_coeff + kf * @log(p) + (nf - kf) * @log(1.0 - p));
}

/// Binomial CDF: P(X <= k).
pub fn binomialCdf(k: u64, n: u64, p: f64) f64 {
    if (k >= n) return 1.0;
    // I_{1-p}(n-k, k+1)
    return 1.0 - incBeta(p, @as(f64, @floatFromInt(k + 1)), @as(f64, @floatFromInt(n - k)));
}

// ---- Gamma Distribution ----------------------------------------------------

/// Gamma PDF with shape alpha and rate beta.
pub fn gammaPdf(x: f64, alpha: f64, beta: f64) f64 {
    if (x <= 0.0) return 0.0;
    return @exp((alpha - 1.0) * @log(x) - beta * x + alpha * @log(beta) - lgamma(alpha));
}

/// Gamma CDF.
pub fn gammaCdf(x: f64, alpha: f64, beta: f64) f64 {
    if (x <= 0.0) return 0.0;
    return incGamma(alpha, beta * x);
}

// ---- Beta Distribution -----------------------------------------------------

/// Beta PDF with parameters alpha, beta.
pub fn betaPdf(x: f64, alpha: f64, beta: f64) f64 {
    if (x <= 0.0 or x >= 1.0) return 0.0;
    return @exp((alpha - 1.0) * @log(x) + (beta - 1.0) * @log(1.0 - x) - lgamma(alpha) - lgamma(beta) + lgamma(alpha + beta));
}

/// Beta CDF.
pub fn betaCdf(x: f64, alpha: f64, beta: f64) f64 {
    return incBeta(x, alpha, beta);
}

// ============================================================================
// Descriptive Statistics
// ============================================================================

/// Arithmetic mean of a slice.
pub fn mean(data: []const f64) f64 {
    if (data.len == 0) return 0.0;
    var sum: f64 = 0.0;
    for (data) |v| sum += v;
    return sum / @as(f64, @floatFromInt(data.len));
}

/// Population variance (biased). Pass ddof=1 externally for sample variance.
pub fn variance(data: []const f64) f64 {
    return varianceDdof(data, 0);
}

pub fn varianceDdof(data: []const f64, ddof: u64) f64 {
    if (data.len <= ddof) return 0.0;
    const mu = mean(data);
    var sum_sq: f64 = 0.0;
    for (data) |v| {
        const d = v - mu;
        sum_sq += d * d;
    }
    return sum_sq / @as(f64, @floatFromInt(data.len - ddof));
}

/// Standard deviation.
pub fn stddev(data: []const f64) f64 {
    return @sqrt(variance(data));
}

pub fn stddevDdof(data: []const f64, ddof: u64) f64 {
    return @sqrt(varianceDdof(data, ddof));
}

/// Median (requires allocation for sorting a copy).
pub fn median(data: []const f64, allocator: Allocator) !f64 {
    if (data.len == 0) return 0.0;
    const buf = try allocator.alloc(f64, data.len);
    defer allocator.free(buf);
    @memcpy(buf, data);
    sort.pdq(f64, buf, {}, comptime sort.asc(f64));
    const n = buf.len;
    if (n % 2 == 1) {
        return buf[n / 2];
    }
    return (buf[n / 2 - 1] + buf[n / 2]) / 2.0;
}

/// Percentile (0-100 scale). Linear interpolation.
pub fn percentile(data: []const f64, p: f64, allocator: Allocator) !f64 {
    if (data.len == 0) return 0.0;
    const buf = try allocator.alloc(f64, data.len);
    defer allocator.free(buf);
    @memcpy(buf, data);
    sort.pdq(f64, buf, {}, comptime sort.asc(f64));
    const n = @as(f64, @floatFromInt(buf.len));
    const idx = (p / 100.0) * (n - 1.0);
    const lo = @as(usize, @intFromFloat(@floor(idx)));
    const hi = @as(usize, @intFromFloat(@ceil(idx)));
    if (lo == hi) return buf[lo];
    const frac = idx - @floor(idx);
    return buf[lo] * (1.0 - frac) + buf[hi] * frac;
}

/// Sample skewness (Fisher).
pub fn skewness(data: []const f64) f64 {
    if (data.len < 3) return 0.0;
    const n = @as(f64, @floatFromInt(data.len));
    const mu = mean(data);
    var m2: f64 = 0.0;
    var m3: f64 = 0.0;
    for (data) |v| {
        const d = v - mu;
        m2 += d * d;
        m3 += d * d * d;
    }
    m2 /= n;
    m3 /= n;
    if (m2 == 0.0) return 0.0;
    return m3 / math.pow(f64, m2, 1.5);
}

/// Excess kurtosis (Fisher definition, normal = 0).
pub fn kurtosis(data: []const f64) f64 {
    if (data.len < 4) return 0.0;
    const n = @as(f64, @floatFromInt(data.len));
    const mu = mean(data);
    var m2: f64 = 0.0;
    var m4: f64 = 0.0;
    for (data) |v| {
        const d = v - mu;
        const d2 = d * d;
        m2 += d2;
        m4 += d2 * d2;
    }
    m2 /= n;
    m4 /= n;
    if (m2 == 0.0) return 0.0;
    return m4 / (m2 * m2) - 3.0;
}

/// Sample covariance between x and y.
pub fn covariance(x: []const f64, y: []const f64) f64 {
    const n = @min(x.len, y.len);
    if (n < 2) return 0.0;
    const mx = mean(x[0..n]);
    const my = mean(y[0..n]);
    var sum: f64 = 0.0;
    for (0..n) |i| {
        sum += (x[i] - mx) * (y[i] - my);
    }
    return sum / @as(f64, @floatFromInt(n - 1));
}

/// Pearson correlation coefficient.
pub fn correlation(x: []const f64, y: []const f64) f64 {
    const n = @min(x.len, y.len);
    if (n < 2) return 0.0;
    const mx = mean(x[0..n]);
    const my = mean(y[0..n]);
    var sxy: f64 = 0.0;
    var sxx: f64 = 0.0;
    var syy: f64 = 0.0;
    for (0..n) |i| {
        const dx = x[i] - mx;
        const dy = y[i] - my;
        sxy += dx * dy;
        sxx += dx * dx;
        syy += dy * dy;
    }
    const denom = @sqrt(sxx * syy);
    if (denom == 0.0) return 0.0;
    return sxy / denom;
}

// ============================================================================
// Hypothesis Tests
// ============================================================================

pub const TestResult = struct {
    statistic: f64,
    p_value: f64,
    df: f64,
};

/// One-sample t-test: tests whether the mean of data equals mu0.
pub fn tTestOneSample(data: []const f64, mu0: f64) TestResult {
    const n = @as(f64, @floatFromInt(data.len));
    const x_bar = mean(data);
    const s = stddevDdof(data, 1);
    const t_stat = (x_bar - mu0) / (s / @sqrt(n));
    const df = n - 1.0;
    // Two-tailed p-value
    const p_val = 2.0 * (1.0 - studentCdf(@abs(t_stat), df));
    return .{ .statistic = t_stat, .p_value = p_val, .df = df };
}

/// Welch's two-sample t-test (unequal variances).
pub fn tTestTwoSample(data1: []const f64, data2: []const f64) TestResult {
    const n1 = @as(f64, @floatFromInt(data1.len));
    const n2 = @as(f64, @floatFromInt(data2.len));
    const m1 = mean(data1);
    const m2 = mean(data2);
    const v1 = varianceDdof(data1, 1);
    const v2 = varianceDdof(data2, 1);
    const se = @sqrt(v1 / n1 + v2 / n2);
    const t_stat = (m1 - m2) / se;

    // Welch-Satterthwaite degrees of freedom
    const vn1 = v1 / n1;
    const vn2 = v2 / n2;
    const num = (vn1 + vn2) * (vn1 + vn2);
    const den = vn1 * vn1 / (n1 - 1.0) + vn2 * vn2 / (n2 - 1.0);
    const df = num / den;

    const p_val = 2.0 * (1.0 - studentCdf(@abs(t_stat), df));
    return .{ .statistic = t_stat, .p_value = p_val, .df = df };
}

/// Chi-squared goodness-of-fit test.
pub fn chiSquaredTest(observed: []const f64, expected: []const f64) TestResult {
    const n = @min(observed.len, expected.len);
    var chi2: f64 = 0.0;
    for (0..n) |i| {
        if (expected[i] > 0.0) {
            const d = observed[i] - expected[i];
            chi2 += d * d / expected[i];
        }
    }
    const df = @as(f64, @floatFromInt(n)) - 1.0;
    const p_val = 1.0 - chi2Cdf(chi2, df);
    return .{ .statistic = chi2, .p_value = p_val, .df = df };
}

/// One-way ANOVA F-test. Groups is a slice of slices.
pub fn anovaOneWay(groups: []const []const f64) TestResult {
    const k = @as(f64, @floatFromInt(groups.len));
    var total_n: usize = 0;
    var grand_sum: f64 = 0.0;
    for (groups) |g| {
        total_n += g.len;
        for (g) |v| grand_sum += v;
    }
    const n_total = @as(f64, @floatFromInt(total_n));
    const grand_mean = grand_sum / n_total;

    // Between-group sum of squares
    var ss_between: f64 = 0.0;
    // Within-group sum of squares
    var ss_within: f64 = 0.0;
    for (groups) |g| {
        const ni = @as(f64, @floatFromInt(g.len));
        const gi_mean = mean(g);
        const d = gi_mean - grand_mean;
        ss_between += ni * d * d;
        for (g) |v| {
            const dw = v - gi_mean;
            ss_within += dw * dw;
        }
    }

    const df_between = k - 1.0;
    const df_within = n_total - k;
    const ms_between = ss_between / df_between;
    const ms_within = ss_within / df_within;
    const f_stat = ms_between / ms_within;
    const p_val = 1.0 - fCdf(f_stat, df_between, df_within);
    return .{ .statistic = f_stat, .p_value = p_val, .df = df_between };
}

// ============================================================================
// Tests
// ============================================================================

test "erf basic values" {
    const tolerance = 1e-6;
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), erf(0.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.8427007929), erf(1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, -0.8427007929), erf(-1.0), tolerance);
}

test "lgamma basic values" {
    const tolerance = 1e-6;
    // lgamma(1) = 0, lgamma(2) = 0, lgamma(0.5) = ln(sqrt(pi))
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), lgamma(1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), lgamma(2.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.5723649429), lgamma(0.5), tolerance);
}

test "normal pdf/cdf" {
    const tolerance = 1e-6;
    // Standard normal at 0
    try std.testing.expectApproxEqAbs(@as(f64, 0.3989422804), normalPdf(0.0, 0.0, 1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.5), normalCdf(0.0, 0.0, 1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.8413447461), normalCdf(1.0, 0.0, 1.0), tolerance);
}

test "normal ppf roundtrip" {
    const tolerance = 1e-4;
    const p_vals = [_]f64{ 0.01, 0.05, 0.25, 0.5, 0.75, 0.95, 0.99 };
    for (p_vals) |p| {
        const x = normalPpf(p, 0.0, 1.0);
        const p2 = normalCdf(x, 0.0, 1.0);
        try std.testing.expectApproxEqAbs(p, p2, tolerance);
    }
}

test "exponential distribution" {
    const tolerance = 1e-6;
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), expPdf(0.0, 1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), expCdf(0.0, 1.0), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 0.6321205588), expCdf(1.0, 1.0), tolerance);
}

test "descriptive stats" {
    const data = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0 };
    const tolerance = 1e-10;
    try std.testing.expectApproxEqAbs(@as(f64, 3.0), mean(&data), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 2.0), variance(&data), tolerance);
    try std.testing.expectApproxEqAbs(@as(f64, 2.5), varianceDdof(&data, 1), tolerance);
}

test "xoshiro256 rng produces values in [0,1)" {
    var rng = Xoshiro256.init(42);
    for (0..1000) |_| {
        const v = rng.uniform();
        try std.testing.expect(v >= 0.0 and v < 1.0);
    }
}

test "poisson pmf" {
    const tolerance = 1e-6;
    // P(X=0) for lambda=1 = e^-1
    try std.testing.expectApproxEqAbs(@as(f64, 0.3678794412), poissonPmf(0, 1.0), tolerance);
    // P(X=1) for lambda=1 = e^-1
    try std.testing.expectApproxEqAbs(@as(f64, 0.3678794412), poissonPmf(1, 1.0), tolerance);
}

test "binomial pmf" {
    const tolerance = 1e-6;
    // P(X=0) for n=10, p=0.5 = (0.5)^10
    try std.testing.expectApproxEqAbs(@as(f64, 0.0009765625), binomialPmf(0, 10, 0.5), tolerance);
}
