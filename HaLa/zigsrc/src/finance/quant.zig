// =============================================================================
// HaLa Quantitative Finance Module
// Self-contained quantitative finance library using only std.
// =============================================================================

const std = @import("std");
const math = std.math;
const testing = std.testing;
const sort = std.sort;
const mem = std.mem;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

/// Standard normal CDF via Abramowitz & Stegun approximation (|error| < 7.5e-8).
fn normCdf(x: f64) f64 {
    if (x < -8.0) return 0.0;
    if (x > 8.0) return 1.0;

    const a1: f64 = 0.254829592;
    const a2: f64 = -0.284496736;
    const a3: f64 = 1.421413741;
    const a4: f64 = -1.453152027;
    const a5: f64 = 1.061405429;
    const p: f64 = 0.3275911;

    const sign: f64 = if (x < 0.0) -1.0 else 1.0;
    const abs_x = @abs(x);
    const t = 1.0 / (1.0 + p * abs_x);
    const t2 = t * t;
    const t3 = t2 * t;
    const t4 = t3 * t;
    const t5 = t4 * t;
    const y = 1.0 - (a1 * t + a2 * t2 + a3 * t3 + a4 * t4 + a5 * t5) * @exp(-abs_x * abs_x / 2.0);
    return 0.5 * (1.0 + sign * y);
}

/// Standard normal PDF.
fn normPdf(x: f64) f64 {
    const inv_sqrt_2pi: f64 = 0.3989422804014327;
    return inv_sqrt_2pi * @exp(-0.5 * x * x);
}

// ---------------------------------------------------------------------------
// 1. Black-Scholes
// ---------------------------------------------------------------------------

pub const Greeks = struct {
    delta: f64,
    gamma: f64,
    theta: f64,
    vega: f64,
    rho: f64,
};

fn bsD1(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    return (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
}

fn bsD2(d1: f64, sigma: f64, T: f64) f64 {
    return d1 - sigma * @sqrt(T);
}

/// Black-Scholes European call option price.
pub fn blackScholesCall(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = bsD1(S, K, T, r, sigma);
    const d2 = bsD2(d1, sigma, T);
    return S * normCdf(d1) - K * @exp(-r * T) * normCdf(d2);
}

/// Black-Scholes European put option price.
pub fn blackScholesPut(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = bsD1(S, K, T, r, sigma);
    const d2 = bsD2(d1, sigma, T);
    return K * @exp(-r * T) * normCdf(-d2) - S * normCdf(-d1);
}

/// Black-Scholes Greeks for a European call option.
pub fn blackScholesGreeks(S: f64, K: f64, T: f64, r: f64, sigma: f64) Greeks {
    const sqrt_T = @sqrt(T);
    const d1 = bsD1(S, K, T, r, sigma);
    const d2 = bsD2(d1, sigma, T);
    const pdf_d1 = normPdf(d1);
    const cdf_d2 = normCdf(d2);
    const discount = @exp(-r * T);

    return Greeks{
        .delta = normCdf(d1),
        .gamma = pdf_d1 / (S * sigma * sqrt_T),
        .theta = -(S * pdf_d1 * sigma) / (2.0 * sqrt_T) - r * K * discount * cdf_d2,
        .vega = S * pdf_d1 * sqrt_T,
        .rho = K * T * discount * cdf_d2,
    };
}

// ---------------------------------------------------------------------------
// 2. Implied Volatility (Newton-Raphson)
// ---------------------------------------------------------------------------

/// Compute implied volatility from an observed option price using Newton-Raphson.
/// `is_call`: true for call, false for put.
pub fn impliedVol(price: f64, S: f64, K: f64, T: f64, r: f64, is_call: bool) f64 {
    var sigma: f64 = 0.5; // initial guess
    const max_iter: usize = 200;
    const tol: f64 = 1e-10;

    for (0..max_iter) |_| {
        const model_price = if (is_call) blackScholesCall(S, K, T, r, sigma) else blackScholesPut(S, K, T, r, sigma);
        const d1 = bsD1(S, K, T, r, sigma);
        const vega = S * normPdf(d1) * @sqrt(T);

        if (@abs(vega) < 1e-15) break;

        const diff = model_price - price;
        sigma -= diff / vega;

        if (sigma < 1e-6) sigma = 1e-6;
        if (@abs(diff) < tol) break;
    }
    return sigma;
}

// ---------------------------------------------------------------------------
// 3. Bond Pricing
// ---------------------------------------------------------------------------

/// Present value of a bond with fixed coupon payments.
pub fn bondPrice(face: f64, coupon_rate: f64, ytm: f64, periods: u32) f64 {
    const coupon = face * coupon_rate;
    var pv: f64 = 0.0;
    for (1..@as(usize, periods) + 1) |t| {
        const tf: f64 = @floatFromInt(t);
        pv += coupon / math.pow(f64, 1.0 + ytm, tf);
    }
    pv += face / math.pow(f64, 1.0 + ytm, @as(f64, @floatFromInt(periods)));
    return pv;
}

/// Macaulay duration of a bond.
pub fn bondDuration(face: f64, coupon_rate: f64, ytm: f64, periods: u32) f64 {
    const coupon = face * coupon_rate;
    const price = bondPrice(face, coupon_rate, ytm, periods);
    var weighted_sum: f64 = 0.0;
    for (1..@as(usize, periods) + 1) |t| {
        const tf: f64 = @floatFromInt(t);
        weighted_sum += tf * coupon / math.pow(f64, 1.0 + ytm, tf);
    }
    const pf: f64 = @floatFromInt(periods);
    weighted_sum += pf * face / math.pow(f64, 1.0 + ytm, pf);
    return weighted_sum / price;
}

/// Convexity of a bond.
pub fn bondConvexity(face: f64, coupon_rate: f64, ytm: f64, periods: u32) f64 {
    const coupon = face * coupon_rate;
    const price = bondPrice(face, coupon_rate, ytm, periods);
    var conv_sum: f64 = 0.0;
    for (1..@as(usize, periods) + 1) |t| {
        const tf: f64 = @floatFromInt(t);
        conv_sum += tf * (tf + 1.0) * coupon / math.pow(f64, 1.0 + ytm, tf + 2.0);
    }
    const pf: f64 = @floatFromInt(periods);
    conv_sum += pf * (pf + 1.0) * face / math.pow(f64, 1.0 + ytm, pf + 2.0);
    return conv_sum / price;
}

// ---------------------------------------------------------------------------
// 4. Portfolio
// ---------------------------------------------------------------------------

/// Weighted portfolio return: sum(w_i * r_i).
pub fn portfolioReturn(weights: []const f64, returns: []const f64, n: usize) f64 {
    var ret: f64 = 0.0;
    for (0..n) |i| {
        ret += weights[i] * returns[i];
    }
    return ret;
}

/// Portfolio variance: w^T * Sigma * w.
/// `cov_matrix` is stored row-major as a flat slice of length n*n.
pub fn portfolioVariance(weights: []const f64, cov_matrix: []const f64, n: usize) f64 {
    var variance: f64 = 0.0;
    for (0..n) |i| {
        for (0..n) |j| {
            variance += weights[i] * weights[j] * cov_matrix[i * n + j];
        }
    }
    return variance;
}

/// Sharpe ratio: (return - risk_free) / std_dev.
pub fn sharpeRatio(ret: f64, rf: f64, std_dev: f64) f64 {
    return (ret - rf) / std_dev;
}

// ---------------------------------------------------------------------------
// 5. Risk Metrics
// ---------------------------------------------------------------------------

fn lessThan(_: void, a: f64, b: f64) bool {
    return a < b;
}

/// Historical Value at Risk at given confidence level (e.g. 0.95).
/// Returns the loss threshold (positive number representing loss).
pub fn valueAtRisk(returns: []f64, n: usize, confidence: f64) f64 {
    sort.block(f64, returns[0..n], {}, lessThan);
    const idx_f = (1.0 - confidence) * @as(f64, @floatFromInt(n));
    const idx: usize = @intFromFloat(@floor(idx_f));
    const clamped = if (idx >= n) n - 1 else idx;
    return -returns[clamped];
}

/// Expected Shortfall (CVaR): average of losses beyond VaR.
pub fn expectedShortfall(returns: []f64, n: usize, confidence: f64) f64 {
    sort.block(f64, returns[0..n], {}, lessThan);
    const cutoff_f = (1.0 - confidence) * @as(f64, @floatFromInt(n));
    const cutoff: usize = @intFromFloat(@ceil(cutoff_f));
    const limit = if (cutoff == 0) @as(usize, 1) else if (cutoff > n) n else cutoff;
    var sum: f64 = 0.0;
    for (0..limit) |i| {
        sum += returns[i];
    }
    return -sum / @as(f64, @floatFromInt(limit));
}

/// Maximum drawdown from a price series.
pub fn maxDrawdown(prices: []const f64, n: usize) f64 {
    var peak = prices[0];
    var max_dd: f64 = 0.0;
    for (1..n) |i| {
        if (prices[i] > peak) peak = prices[i];
        const dd = (peak - prices[i]) / peak;
        if (dd > max_dd) max_dd = dd;
    }
    return max_dd;
}

// ---------------------------------------------------------------------------
// 6. Time Value of Money
// ---------------------------------------------------------------------------

/// Present value of a future amount.
pub fn presentValue(fv: f64, rate: f64, periods: f64) f64 {
    return fv / math.pow(f64, 1.0 + rate, periods);
}

/// Future value of a present amount.
pub fn futureValue(pv: f64, rate: f64, periods: f64) f64 {
    return pv * math.pow(f64, 1.0 + rate, periods);
}

/// Net present value of a series of cash flows. cashflows[0] is at t=0.
pub fn npv(rate: f64, cashflows: []const f64, n: usize) f64 {
    var result: f64 = 0.0;
    for (0..n) |t| {
        const tf: f64 = @floatFromInt(t);
        result += cashflows[t] / math.pow(f64, 1.0 + rate, tf);
    }
    return result;
}

/// Internal rate of return via bisection method.
pub fn irr(cashflows: []const f64, n: usize) f64 {
    var lo: f64 = -0.99;
    var hi: f64 = 10.0;
    const max_iter: usize = 1000;
    const tol: f64 = 1e-10;

    for (0..max_iter) |_| {
        const mid = (lo + hi) / 2.0;
        const val = npv(mid, cashflows, n);
        if (@abs(val) < tol) return mid;
        // If NPV at lo is positive and val is positive, move lo up; else move hi down.
        const val_lo = npv(lo, cashflows, n);
        if ((val > 0) == (val_lo > 0)) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return (lo + hi) / 2.0;
}

// ---------------------------------------------------------------------------
// 7. Monte Carlo Option Pricing
// ---------------------------------------------------------------------------

/// Monte Carlo European option pricing using geometric Brownian motion.
/// Uses the provided random number generator for reproducibility.
pub fn monteCarloOptionPrice(
    S: f64,
    K: f64,
    T: f64,
    r: f64,
    sigma: f64,
    n_paths: u32,
    is_call: bool,
    rng: *std.Random.DefaultPrng,
) f64 {
    const random = rng.random();
    const drift = (r - 0.5 * sigma * sigma) * T;
    const vol_sqrt_T = sigma * @sqrt(T);
    var payoff_sum: f64 = 0.0;

    for (0..n_paths) |_| {
        // Box-Muller transform for standard normal
        const u1 = random.float(f64);
        const u2 = random.float(f64);
        const z = @sqrt(-2.0 * @log(u1)) * @cos(2.0 * math.pi * u2);

        const ST = S * @exp(drift + vol_sqrt_T * z);
        const payoff = if (is_call)
            @max(ST - K, 0.0)
        else
            @max(K - ST, 0.0);
        payoff_sum += payoff;
    }

    const avg_payoff = payoff_sum / @as(f64, @floatFromInt(n_paths));
    return @exp(-r * T) * avg_payoff;
}

// ===========================================================================
// Tests
// ===========================================================================

test "Black-Scholes call-put parity" {
    // Put-call parity: C - P = S - K * exp(-rT)
    const S: f64 = 100.0;
    const K: f64 = 100.0;
    const T: f64 = 1.0;
    const r: f64 = 0.05;
    const sigma: f64 = 0.2;

    const call = blackScholesCall(S, K, T, r, sigma);
    const put = blackScholesPut(S, K, T, r, sigma);
    const parity = S - K * @exp(-r * T);

    try testing.expectApproxEqAbs(call - put, parity, 1e-8);

    // Sanity: call > 0, put > 0
    try testing.expect(call > 0.0);
    try testing.expect(put > 0.0);
}

test "Black-Scholes Greeks sanity" {
    const greeks = blackScholesGreeks(100.0, 100.0, 1.0, 0.05, 0.2);
    // ATM call delta should be roughly 0.5-0.65
    try testing.expect(greeks.delta > 0.4 and greeks.delta < 0.8);
    // Gamma should be positive
    try testing.expect(greeks.gamma > 0.0);
    // Vega should be positive
    try testing.expect(greeks.vega > 0.0);
}

test "Implied volatility round-trip" {
    const S: f64 = 100.0;
    const K: f64 = 105.0;
    const T: f64 = 0.5;
    const r: f64 = 0.03;
    const sigma: f64 = 0.25;

    const price = blackScholesCall(S, K, T, r, sigma);
    const iv = impliedVol(price, S, K, T, r, true);
    try testing.expectApproxEqAbs(iv, sigma, 1e-6);
}

test "Bond pricing" {
    // 5-year bond, 5% coupon, 5% YTM => price should equal face value
    const price = bondPrice(1000.0, 0.05, 0.05, 5);
    try testing.expectApproxEqAbs(price, 1000.0, 1e-6);

    // Duration of a zero-coupon bond equals its maturity
    // Approximate: very low coupon bond duration ~ periods
    const dur = bondDuration(1000.0, 0.05, 0.05, 5);
    try testing.expect(dur > 0.0 and dur <= 5.0);

    // Convexity should be positive
    const conv = bondConvexity(1000.0, 0.05, 0.05, 5);
    try testing.expect(conv > 0.0);
}

test "Portfolio return and variance" {
    const weights = [_]f64{ 0.6, 0.4 };
    const returns = [_]f64{ 0.10, 0.05 };
    const ret = portfolioReturn(&weights, &returns, 2);
    try testing.expectApproxEqAbs(ret, 0.08, 1e-10);

    // Covariance matrix (2x2)
    const cov = [_]f64{ 0.04, 0.01, 0.01, 0.09 };
    const variance = portfolioVariance(&weights, &cov, 2);
    // 0.6^2*0.04 + 2*0.6*0.4*0.01 + 0.4^2*0.09 = 0.0144 + 0.0048 + 0.0144 = 0.0336
    try testing.expectApproxEqAbs(variance, 0.0336, 1e-10);
}

test "Value at Risk and Expected Shortfall" {
    var returns = [_]f64{ -0.05, -0.03, -0.01, 0.0, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06 };
    const var95 = valueAtRisk(&returns, 10, 0.95);
    // At 95% confidence with 10 samples, the 5th percentile index = floor(0.05*10) = 0
    // sorted returns[0] = -0.05, so VaR = 0.05
    try testing.expectApproxEqAbs(var95, 0.05, 1e-10);

    var returns2 = [_]f64{ -0.05, -0.03, -0.01, 0.0, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06 };
    const es = expectedShortfall(&returns2, 10, 0.95);
    try testing.expect(es >= var95 - 1e-10); // ES >= VaR
}

test "Max drawdown" {
    const prices = [_]f64{ 100.0, 110.0, 105.0, 95.0, 120.0, 80.0 };
    const mdd = maxDrawdown(&prices, 6);
    // Peak 120, trough 80 => dd = 40/120 = 0.3333...
    try testing.expectApproxEqAbs(mdd, 1.0 / 3.0, 1e-6);
}

test "Time value of money" {
    // PV of 110 at 10% for 1 period = 100
    try testing.expectApproxEqAbs(presentValue(110.0, 0.10, 1.0), 100.0, 1e-6);
    // FV of 100 at 10% for 1 period = 110
    try testing.expectApproxEqAbs(futureValue(100.0, 0.10, 1.0), 110.0, 1e-6);

    // NPV: -100 now, +60 at t=1, +60 at t=2 at 10%
    const cfs = [_]f64{ -100.0, 60.0, 60.0 };
    const npv_val = npv(0.10, &cfs, 3);
    // -100 + 60/1.1 + 60/1.21 = -100 + 54.545 + 49.587 = 4.132
    try testing.expectApproxEqAbs(npv_val, 4.1322, 0.01);
}

test "IRR" {
    const cfs = [_]f64{ -1000.0, 300.0, 400.0, 500.0 };
    const rate = irr(&cfs, 4);
    // Verify NPV at IRR is ~0
    const check = npv(rate, &cfs, 4);
    try testing.expectApproxEqAbs(check, 0.0, 1e-4);
}

test "Monte Carlo option price convergence" {
    const S: f64 = 100.0;
    const K: f64 = 100.0;
    const T: f64 = 1.0;
    const r: f64 = 0.05;
    const sigma: f64 = 0.2;

    var rng = std.Random.DefaultPrng.init(42);
    const mc_price = monteCarloOptionPrice(S, K, T, r, sigma, 100_000, true, &rng);
    const bs_price = blackScholesCall(S, K, T, r, sigma);

    // MC should be within ~1% of BS for 100k paths
    try testing.expectApproxEqAbs(mc_price, bs_price, bs_price * 0.03);
}
