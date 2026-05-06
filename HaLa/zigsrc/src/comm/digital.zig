const std = @import("std");
const math = std.math;
const testing = std.testing;

// ---------------------------------------------------------------------------
// SNR conversions
// ---------------------------------------------------------------------------

/// Convert SNR from dB to linear scale.
pub fn snrDb2Linear(snr_db: f64) f64 {
    return math.pow(f64, 10.0, snr_db / 10.0);
}

/// Convert SNR from linear scale to dB.
pub fn snrLinear2Db(snr: f64) f64 {
    return 10.0 * @log(snr) / @log(10.0);
}

// ---------------------------------------------------------------------------
// Gray code
// ---------------------------------------------------------------------------

/// Return the Gray code for a given unsigned integer n.
pub fn grayCode(n: u32) u32 {
    return n ^ (n >> 1);
}

// ---------------------------------------------------------------------------
// BPSK modulation / demodulation
// ---------------------------------------------------------------------------

/// BPSK modulate: bit 0 -> -1.0, bit 1 -> +1.0.
pub fn bpskModulate(bits: []const u8, out: []f64) void {
    const len = @min(bits.len, out.len);
    for (0..len) |i| {
        out[i] = if (bits[i] != 0) 1.0 else -1.0;
    }
}

/// BPSK hard-decision demodulate: >= 0 -> 1, < 0 -> 0.
pub fn bpskDemodulate(symbols: []const f64, out: []u8) void {
    const len = @min(symbols.len, out.len);
    for (0..len) |i| {
        out[i] = if (symbols[i] >= 0.0) 1 else 0;
    }
}

// ---------------------------------------------------------------------------
// QPSK modulation / demodulation
// ---------------------------------------------------------------------------

/// QPSK modulate: consumes pairs of bits. Length of out_i/out_q must be >= bits.len/2.
/// Mapping: (0,0)->(-1,-1), (0,1)->(-1,+1), (1,0)->(+1,-1), (1,1)->(+1,+1).
pub fn qpskModulate(bits: []const u8, out_i: []f64, out_q: []f64) void {
    const n_symbols = @min(bits.len / 2, @min(out_i.len, out_q.len));
    for (0..n_symbols) |k| {
        const b0 = bits[2 * k];
        const b1 = bits[2 * k + 1];
        out_i[k] = if (b0 != 0) 1.0 else -1.0;
        out_q[k] = if (b1 != 0) 1.0 else -1.0;
    }
}

/// QPSK demodulate: hard decision on I and Q independently.
pub fn qpskDemodulate(in_i: []const f64, in_q: []const f64, out: []u8) void {
    const n_symbols = @min(in_i.len, @min(in_q.len, out.len / 2));
    for (0..n_symbols) |k| {
        out[2 * k] = if (in_i[k] >= 0.0) 1 else 0;
        out[2 * k + 1] = if (in_q[k] >= 0.0) 1 else 0;
    }
}

// ---------------------------------------------------------------------------
// M-QAM modulation
// ---------------------------------------------------------------------------

/// M-QAM modulate (square QAM: M = 4, 16, 64, ...).
/// Consumes log2(M) bits per symbol. out_i/out_q length >= bits.len / log2(M).
pub fn qamModulate(bits: []const u8, M: u32, out_i: []f64, out_q: []f64) void {
    const bits_per_symbol = intLog2(M);
    if (bits_per_symbol == 0) return;
    const half_bits = bits_per_symbol / 2;
    const sqrt_m = intSqrt(M);
    const n_symbols = @min(bits.len / bits_per_symbol, @min(out_i.len, out_q.len));

    for (0..n_symbols) |k| {
        const offset = k * bits_per_symbol;
        var val_i: u32 = 0;
        var val_q: u32 = 0;
        for (0..half_bits) |b| {
            if (bits[offset + b] != 0) {
                val_i |= @as(u32, 1) << @intCast(half_bits - 1 - b);
            }
        }
        for (0..half_bits) |b| {
            if (bits[offset + half_bits + b] != 0) {
                val_q |= @as(u32, 1) << @intCast(half_bits - 1 - b);
            }
        }
        // Map to constellation: -(sqrt_m-1), -(sqrt_m-3), ..., (sqrt_m-1)
        const sm_f: f64 = @floatFromInt(sqrt_m);
        out_i[k] = 2.0 * @as(f64, @floatFromInt(val_i)) - (sm_f - 1.0);
        out_q[k] = 2.0 * @as(f64, @floatFromInt(val_q)) - (sm_f - 1.0);
    }
}

fn intLog2(v: u32) u32 {
    if (v == 0) return 0;
    var x = v;
    var r: u32 = 0;
    while (x > 1) : (r += 1) {
        x >>= 1;
    }
    return r;
}

fn intSqrt(v: u32) u32 {
    if (v == 0) return 0;
    var x: u32 = 1;
    while (x * x < v) : (x += 1) {}
    return x;
}

// ---------------------------------------------------------------------------
// Channel models
// ---------------------------------------------------------------------------

/// Add white Gaussian noise to a signal. Uses Box-Muller transform.
/// `snr_db` is the signal-to-noise ratio in dB (assumes signal power = 1).
pub fn awgnChannel(signal: []const f64, snr_db: f64, out: []f64, rng: *std.Random.DefaultPrng) void {
    const len = @min(signal.len, out.len);
    const snr_lin = snrDb2Linear(snr_db);
    const noise_std = 1.0 / math.sqrt(2.0 * snr_lin);
    var random = rng.random();

    var i: usize = 0;
    while (i < len) : (i += 1) {
        const u1 = random.float(f64);
        const u2 = random.float(f64);
        const z = math.sqrt(-2.0 * @log(u1)) * math.cos(2.0 * math.pi * u2);
        out[i] = signal[i] + noise_std * z;
    }
}

/// Binary symmetric channel: flip each bit with probability `error_prob`.
pub fn binarySymmetricChannel(bits: []const u8, error_prob: f64, out: []u8, rng: *std.Random.DefaultPrng) void {
    const len = @min(bits.len, out.len);
    var random = rng.random();
    for (0..len) |i| {
        const r = random.float(f64);
        out[i] = if (r < error_prob) bits[i] ^ 1 else bits[i];
    }
}

// ---------------------------------------------------------------------------
// Hamming (7,4) code
// ---------------------------------------------------------------------------

/// Encode 4 data bits into a 7-bit Hamming codeword. Input: lower 4 bits of `data_4bits`.
/// Returns lower 7 bits: [d1 d2 d3 d4 p1 p2 p3] (systematic form).
pub fn hammingEncode74(data_4bits: u8) u8 {
    const d1: u8 = (data_4bits >> 3) & 1;
    const d2: u8 = (data_4bits >> 2) & 1;
    const d3: u8 = (data_4bits >> 1) & 1;
    const d4: u8 = data_4bits & 1;

    const p1 = d1 ^ d2 ^ d4;
    const p2 = d1 ^ d3 ^ d4;
    const p3 = d2 ^ d3 ^ d4;

    return (d1 << 6) | (d2 << 5) | (d3 << 4) | (d4 << 3) | (p1 << 2) | (p2 << 1) | p3;
}

/// Decode a 7-bit Hamming codeword, correcting up to 1 bit error.
/// Returns the 4 data bits in the lower nibble.
pub fn hammingDecode74(codeword_7bits: u8) u8 {
    var cw = codeword_7bits & 0x7F;

    const d1: u8 = (cw >> 6) & 1;
    const d2: u8 = (cw >> 5) & 1;
    const d3: u8 = (cw >> 4) & 1;
    const d4: u8 = (cw >> 3) & 1;
    const p1: u8 = (cw >> 2) & 1;
    const p2: u8 = (cw >> 1) & 1;
    const p3: u8 = cw & 1;

    const s1 = p1 ^ d1 ^ d2 ^ d4;
    const s2 = p2 ^ d1 ^ d3 ^ d4;
    const s3 = p3 ^ d2 ^ d3 ^ d4;

    const syndrome: u8 = (s1 << 2) | (s2 << 1) | s3;

    if (syndrome != 0) {
        // Syndrome maps to error position (1-indexed in the non-systematic view).
        // Map syndrome to bit position in our systematic layout.
        const error_pos: ?u3 = switch (syndrome) {
            0b011 => 6, // d1
            0b101 => 5, // d2
            0b110 => 4, // d3
            0b111 => 3, // d4
            0b100 => 2, // p1
            0b010 => 1, // p2
            0b001 => 0, // p3
            else => null,
        };
        if (error_pos) |pos| {
            cw ^= @as(u8, 1) << pos;
        }
    }

    return ((cw >> 6) & 1) << 3 |
        ((cw >> 5) & 1) << 2 |
        ((cw >> 4) & 1) << 1 |
        ((cw >> 3) & 1);
}

// ---------------------------------------------------------------------------
// CRC-32
// ---------------------------------------------------------------------------

/// Compute CRC-32 (ISO 3309 / ITU-T V.42 polynomial 0xEDB88320 reflected).
pub fn crc32(data: []const u8, len: usize) u32 {
    const actual_len = @min(len, data.len);
    var crc: u32 = 0xFFFFFFFF;
    for (0..actual_len) |i| {
        crc ^= @as(u32, data[i]);
        for (0..8) |_| {
            if (crc & 1 == 1) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc ^ 0xFFFFFFFF;
}

// ---------------------------------------------------------------------------
// Information theory
// ---------------------------------------------------------------------------

/// Shannon entropy H(X) = -sum(p * log2(p)) for a discrete distribution.
pub fn entropy(probs: []const f64, n: usize) f64 {
    const count = @min(n, probs.len);
    var h: f64 = 0;
    const ln2 = @log(2.0);
    for (0..count) |i| {
        const p = probs[i];
        if (p > 0.0) {
            h -= p * @log(p) / ln2;
        }
    }
    return h;
}

/// Mutual information I(X;Y) = sum_xy p(x,y) * log2(p(x,y) / (p(x)*p(y))).
/// `joint` is row-major nx*ny, `marginal_x` has nx entries, `marginal_y` has ny entries.
pub fn mutualInformation(
    joint: []const f64,
    marginal_x: []const f64,
    marginal_y: []const f64,
    nx: usize,
    ny: usize,
) f64 {
    var mi: f64 = 0;
    const ln2 = @log(2.0);
    for (0..nx) |i| {
        for (0..ny) |j| {
            const pxy = joint[i * ny + j];
            const px = marginal_x[i];
            const py = marginal_y[j];
            if (pxy > 0.0 and px > 0.0 and py > 0.0) {
                mi += pxy * @log(pxy / (px * py)) / ln2;
            }
        }
    }
    return mi;
}

/// Shannon channel capacity C = log2(1 + SNR) in bits/s/Hz.
pub fn channelCapacity(snr_linear: f64) f64 {
    return @log(1.0 + snr_linear) / @log(2.0);
}

// ---------------------------------------------------------------------------
// Bit error rate
// ---------------------------------------------------------------------------

/// Compute the bit error rate between transmitted and received bit sequences.
pub fn bitErrorRate(tx: []const u8, rx: []const u8, n: usize) f64 {
    const count = @min(n, @min(tx.len, rx.len));
    if (count == 0) return 0;
    var errors: u64 = 0;
    for (0..count) |i| {
        if (tx[i] != rx[i]) errors += 1;
    }
    return @as(f64, @floatFromInt(errors)) / @as(f64, @floatFromInt(count));
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

const eps = 1e-9;

test "BPSK roundtrip" {
    const bits = [_]u8{ 1, 0, 1, 1, 0, 0, 1, 0 };
    var symbols: [8]f64 = undefined;
    bpskModulate(&bits, &symbols);

    try testing.expectApproxEqAbs(@as(f64, 1.0), symbols[0], eps);
    try testing.expectApproxEqAbs(@as(f64, -1.0), symbols[1], eps);

    var recovered: [8]u8 = undefined;
    bpskDemodulate(&symbols, &recovered);
    for (0..8) |i| {
        try testing.expectEqual(bits[i], recovered[i]);
    }
}

test "QPSK roundtrip" {
    const bits = [_]u8{ 0, 1, 1, 0, 1, 1, 0, 0 };
    var out_i: [4]f64 = undefined;
    var out_q: [4]f64 = undefined;
    qpskModulate(&bits, &out_i, &out_q);

    var recovered: [8]u8 = undefined;
    qpskDemodulate(&out_i, &out_q, &recovered);
    for (0..8) |i| {
        try testing.expectEqual(bits[i], recovered[i]);
    }
}

test "Hamming (7,4) encode/decode no error" {
    // Test all 16 possible 4-bit data words.
    for (0..16) |d| {
        const data: u8 = @intCast(d);
        const cw = hammingEncode74(data);
        const decoded = hammingDecode74(cw);
        try testing.expectEqual(data, decoded);
    }
}

test "Hamming (7,4) single-bit error correction" {
    const data: u8 = 0b1011;
    const cw = hammingEncode74(data);

    // Flip each of the 7 bits and verify correction.
    for (0..7) |bit| {
        const corrupted = cw ^ (@as(u8, 1) << @intCast(bit));
        const decoded = hammingDecode74(corrupted);
        try testing.expectEqual(data, decoded);
    }
}

test "CRC-32: known value" {
    // CRC-32 of "123456789" should be 0xCBF43926.
    const data = "123456789";
    const result = crc32(data, data.len);
    try testing.expectEqual(@as(u32, 0xCBF43926), result);
}

test "entropy: fair coin" {
    const probs = [_]f64{ 0.5, 0.5 };
    const h = entropy(&probs, 2);
    try testing.expectApproxEqAbs(@as(f64, 1.0), h, eps);
}

test "entropy: certain outcome" {
    const probs = [_]f64{ 1.0, 0.0 };
    const h = entropy(&probs, 2);
    try testing.expectApproxEqAbs(@as(f64, 0.0), h, eps);
}

test "channel capacity: SNR=1 -> 1 bit" {
    const c = channelCapacity(1.0);
    try testing.expectApproxEqAbs(@as(f64, 1.0), c, eps);
}

test "SNR conversions roundtrip" {
    const db: f64 = 10.0;
    const lin = snrDb2Linear(db);
    const back = snrLinear2Db(lin);
    try testing.expectApproxEqAbs(db, back, 1e-6);
}

test "Gray code first 8 values" {
    const expected = [_]u32{ 0, 1, 3, 2, 6, 7, 5, 4 };
    for (0..8) |i| {
        try testing.expectEqual(expected[i], grayCode(@intCast(i)));
    }
}

test "bit error rate" {
    const tx = [_]u8{ 1, 0, 1, 1, 0, 0, 1, 0, 1, 1 };
    const rx = [_]u8{ 1, 0, 0, 1, 0, 1, 1, 0, 1, 0 };
    const ber = bitErrorRate(&tx, &rx, 10);
    try testing.expectApproxEqAbs(@as(f64, 0.3), ber, eps);
}

test "mutual information: independent variables" {
    // If X and Y are independent, MI = 0.
    const joint = [_]f64{ 0.25, 0.25, 0.25, 0.25 };
    const mx = [_]f64{ 0.5, 0.5 };
    const my = [_]f64{ 0.5, 0.5 };
    const mi = mutualInformation(&joint, &mx, &my, 2, 2);
    try testing.expectApproxEqAbs(@as(f64, 0.0), mi, eps);
}
