//! HaLa Signal Processing — core DSP algorithms in Zig.
//! Self-contained: only depends on std.
const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;
const testing = std.testing;

// ============================================================
// FFT
// ============================================================

/// Bit-reverse an index of  bits.
fn bitReverse(val: usize, log2n: u6) usize {
    var v = val;
    var r: usize = 0;
    for (0..@as(usize, log2n)) |_| {
        r = (r << 1) | (v & 1);
        v >>= 1;
    }
    return r;
}

/// Cooley-Tukey radix-2 DIT FFT.   must be a power of 2.
/// / are inputs; results written to /.
pub fn fft(x_re: []const f64, x_im: []const f64, out_re: []f64, out_im: []f64) void {
    const n = x_re.len;
    std.debug.assert(n > 0 and (n & (n - 1)) == 0);
    const log2n: u6 = @intCast(math.log2(n));

    // Bit-reversal permutation
    for (0..n) |i| {
        const j = bitReverse(i, log2n);
        out_re[i] = x_re[j];
        out_im[i] = x_im[j];
    }

    // Butterfly stages
    var size: usize = 2;
    while (size <= n) : (size *= 2) {
        const half = size / 2;
        const angle = -2.0 * math.pi / @as(f64, @floatFromInt(size));
        for (0..n / size) |block| {
            for (0..half) |j| {
                const idx = block * size + j;
                const idx2 = idx + half;
                const w_re = @cos(angle * @as(f64, @floatFromInt(j)));
                const w_im = @sin(angle * @as(f64, @floatFromInt(j)));
                const tre = out_re[idx2] * w_re - out_im[idx2] * w_im;
                const tim = out_re[idx2] * w_im + out_im[idx2] * w_re;
                out_re[idx2] = out_re[idx] - tre;
                out_im[idx2] = out_im[idx] - tim;
                out_re[idx] = out_re[idx] + tre;
                out_im[idx] = out_im[idx] + tim;
            }
        }
    }
}

/// Inverse FFT.
pub fn ifft(x_re: []const f64, x_im: []const f64, out_re: []f64, out_im: []f64) void {
    const n = x_re.len;
    // Conjugate input
    var conj_im: [4096]f64 = undefined;
    for (0..n) |i| conj_im[i] = -x_im[i];
    fft(x_re, conj_im[0..n], out_re, out_im);
    const inv: f64 = 1.0 / @as(f64, @floatFromInt(n));
    for (0..n) |i| {
        out_re[i] *= inv;
        out_im[i] = -out_im[i] * inv;
    }
}

/// Real-input FFT — returns N/2+1 complex values.
pub fn rfft(x: []const f64, out_re: []f64, out_im: []f64) void {
    const n = x.len;
    var im_zero: [4096]f64 = undefined;
    for (0..n) |i| im_zero[i] = 0.0;
    var tmp_re: [4096]f64 = undefined;
    var tmp_im: [4096]f64 = undefined;
    fft(x, im_zero[0..n], tmp_re[0..n], tmp_im[0..n]);
    const m = n / 2 + 1;
    @memcpy(out_re[0..m], tmp_re[0..m]);
    @memcpy(out_im[0..m], tmp_im[0..m]);
}

// ============================================================
// Window Functions
// ============================================================

/// Hann window of length `n`.
pub fn hann(n: usize, out: []f64) void {
    for (0..n) |i| {
        const fi: f64 = @floatFromInt(i);
        const fn_1: f64 = @floatFromInt(n - 1);
        out[i] = 0.5 * (1.0 - @cos(2.0 * math.pi * fi / fn_1));
    }
}

/// Hamming window of length `n`.
pub fn hamming(n: usize, out: []f64) void {
    for (0..n) |i| {
        const fi: f64 = @floatFromInt(i);
        const fn_1: f64 = @floatFromInt(n - 1);
        out[i] = 0.54 - 0.46 * @cos(2.0 * math.pi * fi / fn_1);
    }
}

/// Blackman window of length `n`.
pub fn blackman(n: usize, out: []f64) void {
    for (0..n) |i| {
        const fi: f64 = @floatFromInt(i);
        const fn_1: f64 = @floatFromInt(n - 1);
        const a0 = 0.42;
        const a1 = 0.5;
        const a2 = 0.08;
        out[i] = a0 - a1 * @cos(2.0 * math.pi * fi / fn_1) + a2 * @cos(4.0 * math.pi * fi / fn_1);
    }
}

/// Modified Bessel function I0 (first kind, order 0) — series approximation.
fn besselI0(x: f64) f64 {
    var sum: f64 = 1.0;
    var term: f64 = 1.0;
    for (1..25) |k| {
        const kf: f64 = @floatFromInt(k);
        term *= (x / (2.0 * kf)) * (x / (2.0 * kf));
        sum += term;
    }
    return sum;
}

/// Kaiser window of length `n` with shape parameter `beta`.
pub fn kaiser(n: usize, beta: f64, out: []f64) void {
    const denom = besselI0(beta);
    const fn_1: f64 = @floatFromInt(n - 1);
    for (0..n) |i| {
        const fi: f64 = @floatFromInt(i);
        const ratio = (2.0 * fi / fn_1) - 1.0;
        const arg = beta * @sqrt(1.0 - ratio * ratio);
        out[i] = besselI0(arg) / denom;
    }
}

// ============================================================
// Convolution & Correlation
// ============================================================

/// Linear convolution: out[k] = sum_j x[j] * h[k-j].  out.len must be x.len + h.len - 1.
pub fn convolve(x: []const f64, h: []const f64, out: []f64) void {
    const out_len = x.len + h.len - 1;
    for (0..out_len) |k| out[k] = 0.0;
    for (0..x.len) |i| {
        for (0..h.len) |j| {
            out[i + j] += x[i] * h[j];
        }
    }
}

/// Cross-correlation: out[k] = sum_j x[j] * y[j+k].  out.len must be x.len + y.len - 1.
pub fn correlate(x: []const f64, y: []const f64, out: []f64) void {
    const out_len = x.len + y.len - 1;
    for (0..out_len) |k| out[k] = 0.0;
    const xn = x.len;
    const yn = y.len;
    for (0..out_len) |k| {
        const ki: isize = @intCast(k);
        const offset: isize = ki - @as(isize, @intCast(yn)) + 1;
        var j_start: usize = 0;
        if (offset > 0) j_start = @intCast(offset);
        var j_end: usize = xn;
        if (ki + 1 < xn) j_end = @intCast(ki + 1);
        // Clamp j_end to valid y range
        if (j_end > xn) j_end = xn;
        var sum: f64 = 0.0;
        var j = j_start;
        while (j < j_end) : (j += 1) {
            const yidx_signed: isize = @as(isize, @intCast(j)) - offset;
            if (yidx_signed >= 0 and yidx_signed < @as(isize, @intCast(yn))) {
                const yidx: usize = @intCast(yidx_signed);
                sum += x[j] * y[yidx];
            }
        }
        out[k] = sum;
    }
}

// ============================================================
// FIR Filter Design (windowed sinc)
// ============================================================

/// Normalized sinc: sin(pi*x)/(pi*x), sinc(0)=1.
fn sinc(x: f64) f64 {
    if (@abs(x) < 1e-12) return 1.0;
    const px = math.pi * x;
    return @sin(px) / px;
}

/// FIR lowpass via windowed sinc.  `order` must be even.
pub fn firLowpass(order: usize, cutoff: f64, fs: f64, out: []f64) void {
    const m = order;
    const fc = cutoff / fs;
    const mid: f64 = @as(f64, @floatFromInt(m)) / 2.0;
    var win: [4096]f64 = undefined;
    hann(m + 1, win[0 .. m + 1]);
    for (0..m + 1) |i| {
        const fi: f64 = @floatFromInt(i);
        out[i] = 2.0 * fc * sinc(2.0 * fc * (fi - mid)) * win[i];
    }
}

/// FIR highpass via spectral inversion of lowpass.
pub fn firHighpass(order: usize, cutoff: f64, fs: f64, out: []f64) void {
    firLowpass(order, cutoff, fs, out);
    const m = order;
    for (0..m + 1) |i| out[i] = -out[i];
    out[m / 2] += 1.0;
}

/// FIR bandpass = lowpass(high) - lowpass(low).
pub fn firBandpass(order: usize, low: f64, high: f64, fs: f64, out: []f64) void {
    const m = order;
    var lp_lo: [4096]f64 = undefined;
    var lp_hi: [4096]f64 = undefined;
    firLowpass(order, low, fs, lp_lo[0 .. m + 1]);
    firLowpass(order, high, fs, lp_hi[0 .. m + 1]);
    for (0..m + 1) |i| out[i] = lp_hi[i] - lp_lo[i];
}

// ============================================================
// IIR Filter
// ============================================================

/// Direct Form II transposed IIR filter.
/// `b` = numerator coeffs, `a` = denominator coeffs (a[0] assumed 1).
pub fn iirFilter(b: []const f64, a: []const f64, x: []const f64, out: []f64) void {
    const nb = b.len;
    const na = a.len;
    const nstate = @max(nb, na);
    var state: [256]f64 = undefined;
    for (0..nstate) |i| state[i] = 0.0;

    for (0..x.len) |n| {
        out[n] = b[0] * x[n] + state[0];
        for (0..nstate - 1) |j| {
            state[j] = 0.0;
            if (j + 1 < nb) state[j] += b[j + 1] * x[n];
            if (j + 1 < na) state[j] -= a[j + 1] * out[n];
            if (j + 1 < nstate - 1) state[j] += state[j + 1];
        }
        // Last state element
        if (nstate > 1) {
            state[nstate - 2] = 0.0;
            if (nstate - 1 < nb) state[nstate - 2] += b[nstate - 1] * x[n];
            if (nstate - 1 < na) state[nstate - 2] -= a[nstate - 1] * out[n];
        }
    }
}

/// Zero-phase filtering (forward-backward).
pub fn filtfilt(b: []const f64, a: []const f64, x: []const f64, out: []f64) void {
    const n = x.len;
    var tmp: [4096]f64 = undefined;
    // Forward pass
    iirFilter(b, a, x, tmp[0..n]);
    // Reverse
    var rev: [4096]f64 = undefined;
    for (0..n) |i| rev[i] = tmp[n - 1 - i];
    // Backward pass
    var tmp2: [4096]f64 = undefined;
    iirFilter(b, a, rev[0..n], tmp2[0..n]);
    // Reverse again
    for (0..n) |i| out[i] = tmp2[n - 1 - i];
}

// ============================================================
// Butterworth Filter Design
// ============================================================

/// Result of Butterworth filter design.
pub const ButterworthResult = struct {
    b: [16]f64 = undefined,
    a: [16]f64 = undefined,
    order: usize = 0,
};

/// Design a Butterworth lowpass filter of given order.
/// Uses bilinear transform from analog prototype.
pub fn butterworth(order: usize, cutoff: f64, fs: f64) ButterworthResult {
    var result = ButterworthResult{};
    result.order = order;

    // Pre-warp
    const wc = @tan(math.pi * cutoff / fs);

    // Start with b=[1], a=[1] and cascade second-order sections
    var b_acc: [16]f64 = .{0.0} ** 16;
    var a_acc: [16]f64 = .{0.0} ** 16;
    b_acc[0] = 1.0;
    a_acc[0] = 1.0;
    var b_len: usize = 1;

    for (0..order) |k| {
        // Analog pole angle
        const kf: f64 = @floatFromInt(k);
        const of: f64 = @floatFromInt(order);
        const theta = math.pi * (2.0 * kf + 1.0) / (2.0 * of);
        const real_pole = -@sin(theta);
        const _imag_pole = @cos(theta);
        _ = _imag_pole;

        // First-order section via bilinear: s -> (z-1)/(z+1) * 1/wc
        // H(s) = wc / (s - p) where p = wc * real_pole (for normalized)
        // Bilinear: b1 = [wc, wc], a1 = [1 - wc*real_pole, -(1 + wc*real_pole)]
        // Simplified for real poles only (cascade approach)
        const p = wc * real_pole;
        const b1 = [2]f64{ wc, wc };
        const a1 = [2]f64{ 1.0 - p, -(1.0 + p) };

        // Convolve b_acc with b1
        var new_b: [16]f64 = .{0.0} ** 16;
        var new_a: [16]f64 = .{0.0} ** 16;
        const new_len = b_len + 1;
        for (0..b_len) |i| {
            new_b[i] += b_acc[i] * b1[0];
            new_b[i + 1] += b_acc[i] * b1[1];
            new_a[i] += a_acc[i] * a1[0];
            new_a[i + 1] += a_acc[i] * a1[1];
        }
        b_acc = new_b;
        a_acc = new_a;
        b_len = new_len;
    }

    // Normalize so a[0] = 1
    const norm = a_acc[0];
    for (0..b_len) |i| {
        result.b[i] = b_acc[i] / norm;
        result.a[i] = a_acc[i] / norm;
    }
    return result;
}

// ============================================================
// Resampling
// ============================================================

/// Simple integer-factor decimation (no anti-alias filter).
pub fn decimate(x: []const f64, factor: usize, out: []f64) usize {
    var j: usize = 0;
    var i: usize = 0;
    while (i < x.len) : (i += factor) {
        out[j] = x[i];
        j += 1;
    }
    return j;
}

/// Simple integer-factor interpolation (zero-stuffing + scale).
pub fn interpolate(x: []const f64, factor: usize, out: []f64) usize {
    const out_len = x.len * factor;
    for (0..out_len) |i| out[i] = 0.0;
    for (0..x.len) |i| {
        out[i * factor] = x[i] * @as(f64, @floatFromInt(factor));
    }
    return out_len;
}

/// Linear interpolation resampler.
pub fn resampleLinear(x: []const f64, in_rate: f64, out_rate: f64, out: []f64) usize {
    const ratio = in_rate / out_rate;
    var pos: f64 = 0.0;
    var j: usize = 0;
    while (pos < @as(f64, @floatFromInt(x.len - 1))) {
        const idx: usize = @intFromFloat(pos);
        const frac = pos - @as(f64, @floatFromInt(idx));
        if (idx + 1 < x.len) {
            out[j] = x[idx] * (1.0 - frac) + x[idx + 1] * frac;
        } else {
            out[j] = x[idx];
        }
        j += 1;
        pos += ratio;
    }
    return j;
}

// ============================================================
// Spectral Analysis
// ============================================================

/// Power spectral density via periodogram (N/2+1 values).
pub fn psd(x: []const f64, out: []f64) void {
    const n = x.len;
    var re: [4096]f64 = undefined;
    var im: [4096]f64 = undefined;
    rfft(x, re[0 .. n / 2 + 1], im[0 .. n / 2 + 1]);
    const m = n / 2 + 1;
    const nf: f64 = @floatFromInt(n);
    for (0..m) |i| {
        out[i] = (re[i] * re[i] + im[i] * im[i]) / nf;
    }
}

/// Magnitude spectrum (N/2+1 values).
pub fn magnitude(x: []const f64, out: []f64) void {
    const n = x.len;
    var re: [4096]f64 = undefined;
    var im: [4096]f64 = undefined;
    rfft(x, re[0 .. n / 2 + 1], im[0 .. n / 2 + 1]);
    const m = n / 2 + 1;
    for (0..m) |i| {
        out[i] = @sqrt(re[i] * re[i] + im[i] * im[i]);
    }
}

/// Phase spectrum in radians (N/2+1 values).
pub fn phase(x: []const f64, out: []f64) void {
    const n = x.len;
    var re: [4096]f64 = undefined;
    var im: [4096]f64 = undefined;
    rfft(x, re[0 .. n / 2 + 1], im[0 .. n / 2 + 1]);
    const m = n / 2 + 1;
    for (0..m) |i| {
        out[i] = math.atan2(im[i], re[i]);
    }
}

// ============================================================
// Utility
// ============================================================

/// Compute RMS of a signal.
pub fn rms(x: []const f64) f64 {
    var sum: f64 = 0.0;
    for (x) |v| sum += v * v;
    return @sqrt(sum / @as(f64, @floatFromInt(x.len)));
}

/// Compute energy of a signal.
pub fn energy(x: []const f64) f64 {
    var sum: f64 = 0.0;
    for (x) |v| sum += v * v;
    return sum;
}

/// Compute dB from linear magnitude.
pub fn toDB(x: f64) f64 {
    return 20.0 * @log10(x);
}

/// Compute linear magnitude from dB.
pub fn fromDB(x: f64) f64 {
    return math.pow(f64, 10.0, x / 20.0);
}

// ============================================================
// Tests
// ============================================================

test "FFT of DC signal" {
    const n = 8;
    var re = [_]f64{1.0} ** n;
    var im = [_]f64{0.0} ** n;
    var out_re: [n]f64 = undefined;
    var out_im: [n]f64 = undefined;
    fft(&re, &im, &out_re, &out_im);
    // DC bin should be n, others ~0
    try testing.expectApproxEqAbs(out_re[0], 8.0, 1e-9);
    for (1..n) |i| {
        try testing.expectApproxEqAbs(out_re[i], 0.0, 1e-9);
        try testing.expectApproxEqAbs(out_im[i], 0.0, 1e-9);
    }
}

test "IFFT round-trip" {
    const n = 8;
    var re = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };
    var im = [_]f64{0.0} ** n;
    var fft_re: [n]f64 = undefined;
    var fft_im: [n]f64 = undefined;
    fft(&re, &im, &fft_re, &fft_im);
    var rec_re: [n]f64 = undefined;
    var rec_im: [n]f64 = undefined;
    ifft(&fft_re, &fft_im, &rec_re, &rec_im);
    for (0..n) |i| {
        try testing.expectApproxEqAbs(rec_re[i], re[i], 1e-9);
    }
}

test "Hann window symmetry" {
    const n = 64;
    var w: [n]f64 = undefined;
    hann(n, &w);
    for (0..n / 2) |i| {
        try testing.expectApproxEqAbs(w[i], w[n - 1 - i], 1e-12);
    }
}

test "Convolution with impulse" {
    var x = [_]f64{ 1.0, 2.0, 3.0, 4.0 };
    var h = [_]f64{ 1.0, 0.0, 0.0 };
    var out: [6]f64 = undefined;
    convolve(&x, &h, &out);
    try testing.expectApproxEqAbs(out[0], 1.0, 1e-12);
    try testing.expectApproxEqAbs(out[1], 2.0, 1e-12);
    try testing.expectApproxEqAbs(out[2], 3.0, 1e-12);
    try testing.expectApproxEqAbs(out[3], 4.0, 1e-12);
}

test "RMS of constant signal" {
    var x = [_]f64{3.0} ** 16;
    const r = rms(&x);
    try testing.expectApproxEqAbs(r, 3.0, 1e-12);
}

test "dB round-trip" {
    const val = 0.5;
    const db = toDB(val);
    const back = fromDB(db);
    try testing.expectApproxEqAbs(back, val, 1e-12);
}

test "Decimate by 2" {
    var x = [_]f64{ 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };
    var out: [4]f64 = undefined;
    const len = decimate(&x, 2, &out);
    try testing.expectEqual(len, 4);
    try testing.expectApproxEqAbs(out[0], 1.0, 1e-12);
    try testing.expectApproxEqAbs(out[1], 3.0, 1e-12);
    try testing.expectApproxEqAbs(out[2], 5.0, 1e-12);
    try testing.expectApproxEqAbs(out[3], 7.0, 1e-12);
}
