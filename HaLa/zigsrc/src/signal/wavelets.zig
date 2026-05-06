const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Haar Wavelet Transform
// ═══════════════════════════════════════════════════════════════════

pub fn haarForward(input: []const f64, approx: []f64, detail: []f64) void {
    const n = input.len / 2;
    const inv_sqrt2 = 1.0 / @sqrt(2.0);
    for (0..n) |i| {
        approx[i] = (input[2 * i] + input[2 * i + 1]) * inv_sqrt2;
        detail[i] = (input[2 * i] - input[2 * i + 1]) * inv_sqrt2;
    }
}

pub fn haarInverse(approx: []const f64, detail: []const f64, output: []f64) void {
    const n = approx.len;
    const inv_sqrt2 = 1.0 / @sqrt(2.0);
    for (0..n) |i| {
        output[2 * i] = (approx[i] + detail[i]) * inv_sqrt2;
        output[2 * i + 1] = (approx[i] - detail[i]) * inv_sqrt2;
    }
}

pub fn multiLevelDWT(input: []const f64, coeffs: []f64, levels: usize) void {
    const n = input.len;
    // Copy input to coeffs
    for (0..n) |i| coeffs[i] = input[i];

    var current_len = n;
    var level: usize = 0;
    while (level < levels and current_len >= 2) : (level += 1) {
        const half = current_len / 2;
        var temp: [512]f64 = undefined;
        for (0..current_len) |i| temp[i] = coeffs[i];

        // Approx goes to first half, detail to second half
        for (0..half) |i| {
            const inv_sqrt2 = 1.0 / @sqrt(2.0);
            coeffs[i] = (temp[2 * i] + temp[2 * i + 1]) * inv_sqrt2;
            coeffs[half + i] = (temp[2 * i] - temp[2 * i + 1]) * inv_sqrt2;
        }
        current_len = half;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Continuous Wavelet Transform
// ═══════════════════════════════════════════════════════════════════

pub fn morletWavelet(t: f64) f64 {
    return @exp(-t * t / 2.0) * @cos(5.0 * t);
}

pub fn mexicanHatWavelet(t: f64) f64 {
    return (1.0 - t * t) * @exp(-t * t / 2.0);
}

pub fn cwt(
    signal: []const f64,
    scales: []const f64,
    output: []f64,
    n: usize,
    num_scales: usize,
    wavelet_fn: *const fn (f64) f64,
) void {
    for (0..num_scales) |s| {
        const scale = scales[s];
        for (0..n) |t| {
            var sum: f64 = 0;
            for (0..n) |tau| {
                const x = (@as(f64, @floatFromInt(t)) - @as(f64, @floatFromInt(tau))) / scale;
                sum += signal[tau] * wavelet_fn(x);
            }
            output[s * n + t] = sum / @sqrt(scale);
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Window Functions
// ═══════════════════════════════════════════════════════════════════

pub fn hannWindow(output: []f64, n: usize) void {
    for (0..n) |i| {
        output[i] = 0.5 * (1.0 - @cos(2.0 * math.pi * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n - 1))));
    }
}

pub fn hammingWindow(output: []f64, n: usize) void {
    for (0..n) |i| {
        output[i] = 0.54 - 0.46 * @cos(2.0 * math.pi * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n - 1)));
    }
}

pub fn blackmanWindow(output: []f64, n: usize) void {
    for (0..n) |i| {
        const x = 2.0 * math.pi * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n - 1));
        output[i] = 0.42 - 0.5 * @cos(x) + 0.08 * @cos(2.0 * x);
    }
}

// ═══════════════════════════════════════════════════════════════════
// STFT — Short-Time Fourier Transform
// ═══════════════════════════════════════════════════════════════════

fn dftForward(input_re: []const f64, input_im: []const f64, out_re: []f64, out_im: []f64, n: usize) void {
    for (0..n) |k| {
        var re: f64 = 0;
        var im: f64 = 0;
        for (0..n) |t| {
            const angle = -2.0 * math.pi * @as(f64, @floatFromInt(k)) * @as(f64, @floatFromInt(t)) / @as(f64, @floatFromInt(n));
            re += input_re[t] * @cos(angle) - input_im[t] * @sin(angle);
            im += input_re[t] * @sin(angle) + input_im[t] * @cos(angle);
        }
        out_re[k] = re;
        out_im[k] = im;
    }
}

pub fn stft(
    signal: []const f64,
    sig_len: usize,
    window: []const f64,
    win_len: usize,
    hop: usize,
    out_re: []f64,
    out_im: []f64,
) usize {
    var num_frames: usize = 0;
    var start: usize = 0;
    while (start + win_len <= sig_len) : (start += hop) {
        // Apply window
        var windowed: [256]f64 = undefined;
        var zeros: [256]f64 = undefined;
        for (0..win_len) |i| {
            windowed[i] = signal[start + i] * window[i];
            zeros[i] = 0;
        }

        // DFT
        dftForward(
            windowed[0..win_len],
            zeros[0..win_len],
            out_re[num_frames * win_len .. num_frames * win_len + win_len],
            out_im[num_frames * win_len .. num_frames * win_len + win_len],
            win_len,
        );
        num_frames += 1;
    }
    return num_frames;
}

// ═══════════════════════════════════════════════════════════════════
// LMS Adaptive Filter
// ═══════════════════════════════════════════════════════════════════

pub const LMSFilter = struct {
    weights: [32]f64 = [_]f64{0} ** 32,
    order: usize,
    step_size: f64,

    pub fn init(order: usize, step_size: f64) LMSFilter {
        return LMSFilter{
            .order = order,
            .step_size = step_size,
        };
    }

    pub fn filterStep(self: *LMSFilter, x_buf: []const f64, desired: f64) struct { output: f64, error_val: f64 } {
        // Compute output
        var y: f64 = 0;
        for (0..self.order) |i| {
            y += self.weights[i] * x_buf[i];
        }
        const err = desired - y;

        // Update weights (LMS rule)
        for (0..self.order) |i| {
            self.weights[i] += self.step_size * err * x_buf[i];
        }

        return .{ .output = y, .error_val = err };
    }
};

// ═══════════════════════════════════════════════════════════════════
// Power Spectrum
// ═══════════════════════════════════════════════════════════════════

pub fn computePowerSpectrum(re: []const f64, im: []const f64, power: []f64, n: usize) void {
    for (0..n) |i| {
        power[i] = re[i] * re[i] + im[i] * im[i];
    }
}

pub fn computeMagnitudeSpectrum(re: []const f64, im: []const f64, mag: []f64, n: usize) void {
    for (0..n) |i| {
        mag[i] = @sqrt(re[i] * re[i] + im[i] * im[i]);
    }
}

pub fn computePhaseSpectrum(re: []const f64, im: []const f64, phase: []f64, n: usize) void {
    for (0..n) |i| {
        phase[i] = math.atan2(im[i], re[i]);
    }
}

// ═══════════════════════════════════════════════════════════════════
// Mel Filterbank
// ═══════════════════════════════════════════════════════════════════

fn hzToMel(hz: f64) f64 {
    return 2595.0 * @log(1.0 + hz / 700.0) / @log(10.0);
}

fn melToHz(mel: f64) f64 {
    return 700.0 * (math.pow(f64, 10.0, mel / 2595.0) - 1.0);
}

pub fn melFilterbank(
    filterbank: []f64,
    num_filters: usize,
    fft_size: usize,
    sample_rate: f64,
    low_freq: f64,
    high_freq: f64,
) void {
    const low_mel = hzToMel(low_freq);
    const high_mel = hzToMel(high_freq);

    // Mel points
    var mel_points: [42]f64 = undefined; // max 40 filters + 2
    for (0..num_filters + 2) |i| {
        mel_points[i] = low_mel + @as(f64, @floatFromInt(i)) * (high_mel - low_mel) / @as(f64, @floatFromInt(num_filters + 1));
    }

    // Convert to FFT bins
    var bins: [42]usize = undefined;
    for (0..num_filters + 2) |i| {
        const hz = melToHz(mel_points[i]);
        bins[i] = @intFromFloat(@floor(hz * @as(f64, @floatFromInt(fft_size)) / sample_rate + 0.5));
    }

    // Create triangular filters
    const half_fft = fft_size / 2 + 1;
    for (0..num_filters) |m| {
        for (0..half_fft) |k| {
            const idx = m * half_fft + k;
            if (k < bins[m]) {
                filterbank[idx] = 0;
            } else if (k <= bins[m + 1]) {
                if (bins[m + 1] > bins[m]) {
                    filterbank[idx] = @as(f64, @floatFromInt(k - bins[m])) / @as(f64, @floatFromInt(bins[m + 1] - bins[m]));
                } else {
                    filterbank[idx] = 0;
                }
            } else if (k <= bins[m + 2]) {
                if (bins[m + 2] > bins[m + 1]) {
                    filterbank[idx] = @as(f64, @floatFromInt(bins[m + 2] - k)) / @as(f64, @floatFromInt(bins[m + 2] - bins[m + 1]));
                } else {
                    filterbank[idx] = 0;
                }
            } else {
                filterbank[idx] = 0;
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Autocorrelation
// ═══════════════════════════════════════════════════════════════════

pub fn autocorrelation(signal: []const f64, result: []f64, n: usize, max_lag: usize) void {
    for (0..max_lag) |lag| {
        var sum: f64 = 0;
        for (0..n - lag) |i| {
            sum += signal[i] * signal[i + lag];
        }
        result[lag] = sum / @as(f64, @floatFromInt(n));
    }
}

// ═══════════════════════════════════════════════════════════════════
// Zero-Crossing Rate
// ═══════════════════════════════════════════════════════════════════

pub fn zeroCrossingRate(signal: []const f64, n: usize) f64 {
    var count: usize = 0;
    for (1..n) |i| {
        if ((signal[i] >= 0 and signal[i - 1] < 0) or (signal[i] < 0 and signal[i - 1] >= 0)) {
            count += 1;
        }
    }
    return @as(f64, @floatFromInt(count)) / @as(f64, @floatFromInt(n - 1));
}

// ═══════════════════════════════════════════════════════════════════
// Energy
// ═══════════════════════════════════════════════════════════════════

pub fn signalEnergy(signal: []const f64, n: usize) f64 {
    var sum: f64 = 0;
    for (0..n) |i| sum += signal[i] * signal[i];
    return sum;
}

pub fn signalRMS(signal: []const f64, n: usize) f64 {
    return @sqrt(signalEnergy(signal, n) / @as(f64, @floatFromInt(n)));
}

// ═══════════════════════════════════════════════════════════════════
// Convolution
// ═══════════════════════════════════════════════════════════════════

pub fn convolve(x: []const f64, h: []const f64, y: []f64, nx: usize, nh: usize) void {
    const ny = nx + nh - 1;
    for (0..ny) |n| {
        var sum: f64 = 0;
        for (0..nh) |k| {
            if (n >= k and n - k < nx) {
                sum += x[n - k] * h[k];
            }
        }
        y[n] = sum;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Median Filter
// ═══════════════════════════════════════════════════════════════════

pub fn medianFilter(input: []const f64, output: []f64, n: usize, kernel_size: usize) void {
    const half = kernel_size / 2;
    for (0..n) |i| {
        var buf: [15]f64 = undefined;
        var count: usize = 0;
        var j: usize = if (i >= half) i - half else 0;
        while (j <= i + half and j < n) : (j += 1) {
            buf[count] = input[j];
            count += 1;
        }
        // Simple insertion sort
        for (1..count) |k| {
            const key = buf[k];
            var m: usize = k;
            while (m > 0 and buf[m - 1] > key) : (m -= 1) {
                buf[m] = buf[m - 1];
            }
            buf[m] = key;
        }
        output[i] = buf[count / 2];
    }
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "haar forward-inverse roundtrip" {
    const input = [_]f64{ 1.0, 2.0, 3.0, 4.0 };
    var approx: [2]f64 = undefined;
    var detail: [2]f64 = undefined;
    haarForward(&input, &approx, &detail);

    var reconstructed: [4]f64 = undefined;
    haarInverse(&approx, &detail, &reconstructed);

    for (0..4) |i| {
        try testing.expectApproxEqAbs(reconstructed[i], input[i], 1e-10);
    }
}

test "multiLevelDWT" {
    const input = [_]f64{ 1, 2, 3, 4, 5, 6, 7, 8 };
    var coeffs: [8]f64 = undefined;
    multiLevelDWT(&input, &coeffs, 2);
    // Energy should be preserved
    var energy_in: f64 = 0;
    var energy_out: f64 = 0;
    for (input) |v| energy_in += v * v;
    for (coeffs) |v| energy_out += v * v;
    try testing.expectApproxEqAbs(energy_in, energy_out, 1e-8);
}

test "morlet wavelet" {
    try testing.expectApproxEqAbs(morletWavelet(0.0), 1.0, 1e-10);
    try testing.expect(@abs(morletWavelet(10.0)) < 0.01);
}

test "mexican hat wavelet" {
    try testing.expectApproxEqAbs(mexicanHatWavelet(0.0), 1.0, 1e-10);
    try testing.expect(@abs(mexicanHatWavelet(5.0)) < 0.01);
}

test "hann window" {
    var win: [5]f64 = undefined;
    hannWindow(&win, 5);
    try testing.expectApproxEqAbs(win[0], 0.0, 1e-10);
    try testing.expectApproxEqAbs(win[2], 1.0, 1e-10);
    try testing.expectApproxEqAbs(win[4], 0.0, 1e-10);
}

test "hamming window" {
    var win: [5]f64 = undefined;
    hammingWindow(&win, 5);
    try testing.expect(win[0] > 0.07);
    try testing.expect(win[2] > 0.99);
}

test "power spectrum" {
    const re = [_]f64{ 3.0, 0.0 };
    const im = [_]f64{ 4.0, 1.0 };
    var power: [2]f64 = undefined;
    computePowerSpectrum(&re, &im, &power, 2);
    try testing.expectApproxEqAbs(power[0], 25.0, 1e-10);
    try testing.expectApproxEqAbs(power[1], 1.0, 1e-10);
}

test "LMS filter converges" {
    var lms = LMSFilter.init(3, 0.1);
    // Simple system identification: desired = x[0] + 0.5*x[1]
    var x_buf = [_]f64{ 0, 0, 0 };
    var total_err: f64 = 0;
    for (0..100) |i| {
        // Shift buffer
        x_buf[2] = x_buf[1];
        x_buf[1] = x_buf[0];
        x_buf[0] = @sin(@as(f64, @floatFromInt(i)) * 0.3);
        const desired = x_buf[0] + 0.5 * x_buf[1];
        const result = lms.filterStep(&x_buf, desired);
        total_err += result.error_val * result.error_val;
    }
    // Error should decrease
    try testing.expect(total_err / 100.0 < 1.0);
}

test "autocorrelation" {
    const signal = [_]f64{ 1, 0, -1, 0, 1, 0, -1, 0 };
    var result: [4]f64 = undefined;
    autocorrelation(&signal, &result, 8, 4);
    try testing.expect(result[0] > 0); // lag 0 is always positive
}

test "zero crossing rate" {
    const signal = [_]f64{ 1, -1, 1, -1, 1 };
    const zcr = zeroCrossingRate(&signal, 5);
    try testing.expectApproxEqAbs(zcr, 1.0, 1e-10);
}

test "signal energy and RMS" {
    const signal = [_]f64{ 1, 1, 1, 1 };
    try testing.expectApproxEqAbs(signalEnergy(&signal, 4), 4.0, 1e-10);
    try testing.expectApproxEqAbs(signalRMS(&signal, 4), 1.0, 1e-10);
}

test "convolve" {
    const x = [_]f64{ 1, 2, 3 };
    const h = [_]f64{ 1, 1 };
    var y: [4]f64 = undefined;
    convolve(&x, &h, &y, 3, 2);
    try testing.expectApproxEqAbs(y[0], 1.0, 1e-10);
    try testing.expectApproxEqAbs(y[1], 3.0, 1e-10);
    try testing.expectApproxEqAbs(y[2], 5.0, 1e-10);
    try testing.expectApproxEqAbs(y[3], 3.0, 1e-10);
}

test "median filter" {
    const input = [_]f64{ 1, 100, 3, 4, 5 };
    var output: [5]f64 = undefined;
    medianFilter(&input, &output, 5, 3);
    try testing.expectApproxEqAbs(output[1], 3.0, 1e-10); // spike removed
}

test "hz to mel roundtrip" {
    const hz: f64 = 1000.0;
    const mel = hzToMel(hz);
    const hz2 = melToHz(mel);
    try testing.expectApproxEqAbs(hz, hz2, 1e-6);
}
