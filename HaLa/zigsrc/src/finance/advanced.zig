const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Black-Scholes Option Pricing
// ═══════════════════════════════════════════════════════════════════

fn normalCDF(x: f64) f64 {
    return 0.5 * (1.0 + math.erf(x / @sqrt(2.0)));
}

fn normalPDF(x: f64) f64 {
    return @exp(-0.5 * x * x) / @sqrt(2.0 * math.pi);
}

pub fn blackScholesCall(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    const d2 = d1 - sigma * @sqrt(T);
    return S * normalCDF(d1) - K * @exp(-r * T) * normalCDF(d2);
}

pub fn blackScholesPut(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    const d2 = d1 - sigma * @sqrt(T);
    return K * @exp(-r * T) * normalCDF(-d2) - S * normalCDF(-d1);
}

// ═══════════════════════════════════════════════════════════════════
// Greeks
// ═══════════════════════════════════════════════════════════════════

pub fn delta(S: f64, K: f64, T: f64, r: f64, sigma: f64, is_call: bool) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    return if (is_call) normalCDF(d1) else normalCDF(d1) - 1.0;
}

pub fn gamma(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    return normalPDF(d1) / (S * sigma * @sqrt(T));
}

pub fn vega(S: f64, K: f64, T: f64, r: f64, sigma: f64) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    return S * normalPDF(d1) * @sqrt(T);
}

pub fn theta(S: f64, K: f64, T: f64, r: f64, sigma: f64, is_call: bool) f64 {
    const d1 = (@log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * @sqrt(T));
    const d2 = d1 - sigma * @sqrt(T);
    const term1 = -S * normalPDF(d1) * sigma / (2.0 * @sqrt(T));
    if (is_call) {
        return term1 - r * K * @exp(-r * T) * normalCDF(d2);
    } else {
        return term1 + r * K * @exp(-r * T) * normalCDF(-d2);
    }
}

// ═══════════════════════════════════════════════════════════════════
// Implied Volatility (Newton-Raphson)
// ═══════════════════════════════════════════════════════════════════

pub fn impliedVolatility(market_price: f64, S: f64, K: f64, T: f64, r: f64, is_call: bool) f64 {
    var sigma: f64 = 0.3; // initial guess
    for (0..100) |_| {
        const price = if (is_call) blackScholesCall(S, K, T, r, sigma) else blackScholesPut(S, K, T, r, sigma);
        const v = vega(S, K, T, r, sigma);
        if (@abs(v) < 1e-15) break;
        const diff = price - market_price;
        if (@abs(diff) < 1e-8) break;
        sigma -= diff / v;
        sigma = @max(0.001, @min(5.0, sigma));
    }
    return sigma;
}

// ═══════════════════════════════════════════════════════════════════
// Binomial Tree Option Pricing
// ═══════════════════════════════════════════════════════════════════

pub fn binomialTree(S: f64, K: f64, T: f64, r: f64, sigma: f64, steps: usize, is_call: bool, is_american: bool) f64 {
    const dt = T / @as(f64, @floatFromInt(steps));
    const u = @exp(sigma * @sqrt(dt));
    const d = 1.0 / u;
    const p = (@exp(r * dt) - d) / (u - d);
    const disc = @exp(-r * dt);

    const n = @min(steps, 64);
    var prices: [65]f64 = undefined;

    // Terminal payoffs
    for (0..n + 1) |i| {
        const st = S * math.pow(f64, u, @as(f64, @floatFromInt(n - i))) * math.pow(f64, d, @as(f64, @floatFromInt(i)));
        prices[i] = if (is_call) @max(st - K, 0) else @max(K - st, 0);
    }

    // Backward induction
    var step = n;
    while (step > 0) {
        step -= 1;
        for (0..step + 1) |i| {
            prices[i] = disc * (p * prices[i] + (1.0 - p) * prices[i + 1]);
            if (is_american) {
                const st = S * math.pow(f64, u, @as(f64, @floatFromInt(step - i))) * math.pow(f64, d, @as(f64, @floatFromInt(i)));
                const exercise = if (is_call) @max(st - K, 0) else @max(K - st, 0);
                prices[i] = @max(prices[i], exercise);
            }
        }
    }
    return prices[0];
}

// ═══════════════════════════════════════════════════════════════════
// Portfolio Optimization (Markowitz, 2 assets)
// ═══════════════════════════════════════════════════════════════════

pub fn portfolioReturn(w1: f64, r1: f64, r2: f64) f64 {
    return w1 * r1 + (1.0 - w1) * r2;
}

pub fn portfolioVariance(w1: f64, var1: f64, var2: f64, cov12: f64) f64 {
    const w2 = 1.0 - w1;
    return w1 * w1 * var1 + w2 * w2 * var2 + 2.0 * w1 * w2 * cov12;
}

pub fn optimalWeight(r1: f64, r2: f64, var1: f64, var2: f64, cov12: f64, risk_free: f64) f64 {
    // Maximum Sharpe ratio
    var best_w: f64 = 0;
    var best_sharpe: f64 = -math.inf(f64);

    var w: f64 = 0;
    while (w <= 1.0) : (w += 0.01) {
        const ret = portfolioReturn(w, r1, r2);
        const vol = @sqrt(portfolioVariance(w, var1, var2, cov12));
        if (vol > 0) {
            const sharpe = (ret - risk_free) / vol;
            if (sharpe > best_sharpe) {
                best_sharpe = sharpe;
                best_w = w;
            }
        }
    }
    return best_w;
}

// ═══════════════════════════════════════════════════════════════════
// Risk Metrics
// ═══════════════════════════════════════════════════════════════════

pub fn valueAtRisk(returns: []const f64, n: usize, confidence: f64) f64 {
    // Historical VaR: sort returns, find percentile
    var sorted: [256]f64 = undefined;
    for (0..n) |i| sorted[i] = returns[i];

    // Insertion sort
    for (1..n) |i| {
        const key = sorted[i];
        var j: usize = i;
        while (j > 0 and sorted[j - 1] > key) : (j -= 1) {
            sorted[j] = sorted[j - 1];
        }
        sorted[j] = key;
    }

    const idx: usize = @intFromFloat(@floor((1.0 - confidence) * @as(f64, @floatFromInt(n))));
    return -sorted[idx];
}

pub fn expectedShortfall(returns: []const f64, n: usize, confidence: f64) f64 {
    var sorted: [256]f64 = undefined;
    for (0..n) |i| sorted[i] = returns[i];
    for (1..n) |i| {
        const key = sorted[i];
        var j: usize = i;
        while (j > 0 and sorted[j - 1] > key) : (j -= 1) {
            sorted[j] = sorted[j - 1];
        }
        sorted[j] = key;
    }

    const cutoff: usize = @intFromFloat(@floor((1.0 - confidence) * @as(f64, @floatFromInt(n))));
    var sum: f64 = 0;
    for (0..cutoff + 1) |i| sum += sorted[i];
    return -sum / @as(f64, @floatFromInt(cutoff + 1));
}

// ═══════════════════════════════════════════════════════════════════
// Bond Pricing
// ═══════════════════════════════════════════════════════════════════

pub fn bondPrice(face: f64, coupon_rate: f64, ytm: f64, periods: usize) f64 {
    const coupon = face * coupon_rate;
    var price: f64 = 0;
    for (1..periods + 1) |t| {
        price += coupon / math.pow(f64, 1.0 + ytm, @as(f64, @floatFromInt(t)));
    }
    price += face / math.pow(f64, 1.0 + ytm, @as(f64, @floatFromInt(periods)));
    return price;
}

pub fn bondDuration(face: f64, coupon_rate: f64, ytm: f64, periods: usize) f64 {
    const coupon = face * coupon_rate;
    var weighted_sum: f64 = 0;
    var price: f64 = 0;
    for (1..periods + 1) |t| {
        const tf = @as(f64, @floatFromInt(t));
        const pv = coupon / math.pow(f64, 1.0 + ytm, tf);
        weighted_sum += tf * pv;
        price += pv;
    }
    const tf = @as(f64, @floatFromInt(periods));
    const pv_face = face / math.pow(f64, 1.0 + ytm, tf);
    weighted_sum += tf * pv_face;
    price += pv_face;
    return weighted_sum / price;
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "black-scholes put-call parity" {
    const S: f64 = 100;
    const K: f64 = 100;
    const T: f64 = 1.0;
    const r: f64 = 0.05;
    const sigma: f64 = 0.2;
    const call = blackScholesCall(S, K, T, r, sigma);
    const put = blackScholesPut(S, K, T, r, sigma);
    // C - P = S - K*exp(-rT)
    try testing.expectApproxEqAbs(call - put, S - K * @exp(-r * T), 1e-8);
}

test "delta bounds" {
    const d = delta(100, 100, 1, 0.05, 0.2, true);
    try testing.expect(d > 0 and d < 1);
}

test "gamma positive" {
    const g = gamma(100, 100, 1, 0.05, 0.2);
    try testing.expect(g > 0);
}

test "implied volatility roundtrip" {
    const sigma: f64 = 0.25;
    const price = blackScholesCall(100, 100, 1, 0.05, sigma);
    const iv = impliedVolatility(price, 100, 100, 1, 0.05, true);
    try testing.expectApproxEqAbs(iv, sigma, 1e-4);
}

test "binomial converges to BS" {
    const bs_price = blackScholesCall(100, 100, 1, 0.05, 0.2);
    const bin_price = binomialTree(100, 100, 1, 0.05, 0.2, 50, true, false);
    try testing.expect(@abs(bs_price - bin_price) < 1.0);
}

test "american put >= european put" {
    const euro = binomialTree(100, 100, 1, 0.05, 0.2, 50, false, false);
    const amer = binomialTree(100, 100, 1, 0.05, 0.2, 50, false, true);
    try testing.expect(amer >= euro - 0.01);
}

test "portfolio variance" {
    // Equal weights, uncorrelated
    const v = portfolioVariance(0.5, 0.04, 0.04, 0);
    try testing.expectApproxEqAbs(v, 0.02, 1e-10);
}

test "bond price at par" {
    // When coupon rate = YTM, price = face value
    const price = bondPrice(1000, 0.05, 0.05, 10);
    try testing.expectApproxEqAbs(price, 1000.0, 1.0);
}

test "VaR" {
    const returns = [_]f64{ -0.05, -0.03, -0.01, 0.01, 0.02, 0.03, 0.04, 0.05, 0.06, 0.07 };
    const var95 = valueAtRisk(&returns, 10, 0.95);
    try testing.expect(var95 > 0);
}
