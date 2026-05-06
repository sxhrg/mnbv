const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// LDPC Codes (simplified)
// ═══════════════════════════════════════════════════════════════════

pub fn ldpcEncode(message: []const u8, parity_check: []const u8, codeword: []u8, k: usize, n: usize) void {
    // Systematic encoding: codeword = [message | parity]
    for (0..k) |i| codeword[i] = message[i];
    for (k..n) |j| {
        var bit: u8 = 0;
        for (0..k) |i| {
            bit ^= message[i] & parity_check[(j - k) * k + i];
        }
        codeword[j] = bit;
    }
}

pub fn computeSyndrome(received: []const u8, h_matrix: []const u8, syndrome: []u8, m: usize, n: usize) void {
    for (0..m) |i| {
        var s: u8 = 0;
        for (0..n) |j| {
            s ^= received[j] & h_matrix[i * n + j];
        }
        syndrome[i] = s;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Turbo Codes (simplified interleaver + encoder)
// ═══════════════════════════════════════════════════════════════════

pub fn pseudoRandomInterleaver(output: []usize, n: usize) void {
    // Simple quadratic permutation polynomial interleaver
    for (0..n) |i| {
        output[i] = (7 * i * i + 3 * i + 1) % n;
    }
}

pub fn convolutionalEncode(input: []const u8, output: []u8, n: usize) void {
    // Rate 1/2 convolutional encoder, constraint length 3
    // G1 = 111 (7), G2 = 101 (5)
    var state: u8 = 0;
    for (0..n) |i| {
        const reg = (state << 1) | input[i];
        state = reg & 0x03;
        // Output 1: XOR of all 3 bits
        output[2 * i] = ((reg >> 2) ^ (reg >> 1) ^ reg) & 1;
        // Output 2: XOR of bit 0 and bit 2
        output[2 * i + 1] = ((reg >> 2) ^ reg) & 1;
    }
}

// ═══════════════════════════════════════════════════════════════════
// OFDM (Orthogonal Frequency Division Multiplexing)
// ═══════════════════════════════════════════════════════════════════

pub fn ofdmModulate(symbols_re: []const f64, symbols_im: []const f64, output_re: []f64, output_im: []f64, n_carriers: usize) void {
    // IFFT to generate time-domain signal
    for (0..n_carriers) |t| {
        var re: f64 = 0;
        var im: f64 = 0;
        for (0..n_carriers) |k| {
            const angle = 2.0 * math.pi * @as(f64, @floatFromInt(k)) * @as(f64, @floatFromInt(t)) / @as(f64, @floatFromInt(n_carriers));
            re += symbols_re[k] * @cos(angle) - symbols_im[k] * @sin(angle);
            im += symbols_re[k] * @sin(angle) + symbols_im[k] * @cos(angle);
        }
        output_re[t] = re / @as(f64, @floatFromInt(n_carriers));
        output_im[t] = im / @as(f64, @floatFromInt(n_carriers));
    }
}

pub fn ofdmDemodulate(signal_re: []const f64, signal_im: []const f64, output_re: []f64, output_im: []f64, n_carriers: usize) void {
    // FFT to recover frequency-domain symbols
    for (0..n_carriers) |k| {
        var re: f64 = 0;
        var im: f64 = 0;
        for (0..n_carriers) |t| {
            const angle = -2.0 * math.pi * @as(f64, @floatFromInt(k)) * @as(f64, @floatFromInt(t)) / @as(f64, @floatFromInt(n_carriers));
            re += signal_re[t] * @cos(angle) - signal_im[t] * @sin(angle);
            im += signal_re[t] * @sin(angle) + signal_im[t] * @cos(angle);
        }
        output_re[k] = re;
        output_im[k] = im;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Channel Models
// ═══════════════════════════════════════════════════════════════════

pub fn awgnChannel(signal: []const f64, output: []f64, n: usize, snr_db: f64) void {
    const snr_linear = math.pow(f64, 10.0, snr_db / 10.0);
    // Compute signal power
    var sig_power: f64 = 0;
    for (0..n) |i| sig_power += signal[i] * signal[i];
    sig_power /= @as(f64, @floatFromInt(n));
    const noise_power = sig_power / snr_linear;
    const noise_std = @sqrt(noise_power);

    // Simple noise generation (Box-Muller with LCG)
    var seed: u64 = 54321;
    for (0..n) |i| {
        seed = seed *% 6364136223846793005 +% 1442695040888963407;
        const u1 = @as(f64, @floatFromInt(seed >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
        seed = seed *% 6364136223846793005 +% 1442695040888963407;
        const u2 = @as(f64, @floatFromInt(seed >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
        const noise = @sqrt(-2.0 * @log(@max(u1, 1e-20))) * @cos(2.0 * math.pi * u2);
        output[i] = signal[i] + noise_std * noise;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Modulation Schemes
// ═══════════════════════════════════════════════════════════════════

pub fn bpskModulate(bits: []const u8, output: []f64, n: usize) void {
    for (0..n) |i| {
        output[i] = if (bits[i] == 1) 1.0 else -1.0;
    }
}

pub fn bpskDemodulate(signal: []const f64, bits: []u8, n: usize) void {
    for (0..n) |i| {
        bits[i] = if (signal[i] >= 0) 1 else 0;
    }
}

pub fn qpskModulate(bits: []const u8, out_re: []f64, out_im: []f64, n_symbols: usize) void {
    const inv_sqrt2 = 1.0 / @sqrt(2.0);
    for (0..n_symbols) |i| {
        out_re[i] = if (bits[2 * i] == 1) inv_sqrt2 else -inv_sqrt2;
        out_im[i] = if (bits[2 * i + 1] == 1) inv_sqrt2 else -inv_sqrt2;
    }
}

pub fn qpskDemodulate(in_re: []const f64, in_im: []const f64, bits: []u8, n_symbols: usize) void {
    for (0..n_symbols) |i| {
        bits[2 * i] = if (in_re[i] >= 0) 1 else 0;
        bits[2 * i + 1] = if (in_im[i] >= 0) 1 else 0;
    }
}

// ═══════════════════════════════════════════════════════════════════
// BER Calculation
// ═══════════════════════════════════════════════════════════════════

pub fn bitErrorRate(tx: []const u8, rx: []const u8, n: usize) f64 {
    var errors: usize = 0;
    for (0..n) |i| {
        if (tx[i] != rx[i]) errors += 1;
    }
    return @as(f64, @floatFromInt(errors)) / @as(f64, @floatFromInt(n));
}

// ═══════════════════════════════════════════════════════════════════
// CRC-32
// ═══════════════════════════════════════════════════════════════════

pub fn crc32(data: []const u8, n: usize) u32 {
    var crc: u32 = 0xFFFFFFFF;
    for (0..n) |i| {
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

// ═══════════════════════════════════════════════════════════════════
// Hamming Code (7,4)
// ═══════════════════════════════════════════════════════════════════

pub fn hamming74Encode(data: [4]u8) [7]u8 {
    var code: [7]u8 = undefined;
    code[0] = data[0] ^ data[1] ^ data[3]; // p1
    code[1] = data[0] ^ data[2] ^ data[3]; // p2
    code[2] = data[0]; // d1
    code[3] = data[1] ^ data[2] ^ data[3]; // p3
    code[4] = data[1]; // d2
    code[5] = data[2]; // d3
    code[6] = data[3]; // d4
    return code;
}

pub fn hamming74Decode(received: [7]u8) [4]u8 {
    const s1 = received[0] ^ received[2] ^ received[4] ^ received[6];
    const s2 = received[1] ^ received[2] ^ received[5] ^ received[6];
    const s3 = received[3] ^ received[4] ^ received[5] ^ received[6];
    const error_pos = @as(usize, s1) | (@as(usize, s2) << 1) | (@as(usize, s3) << 2);

    var corrected = received;
    if (error_pos > 0 and error_pos <= 7) {
        corrected[error_pos - 1] ^= 1;
    }
    return [4]u8{ corrected[2], corrected[4], corrected[5], corrected[6] };
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "bpsk modulate-demodulate" {
    const bits = [_]u8{ 1, 0, 1, 1, 0 };
    var signal: [5]f64 = undefined;
    bpskModulate(&bits, &signal, 5);
    var decoded: [5]u8 = undefined;
    bpskDemodulate(&signal, &decoded, 5);
    for (0..5) |i| try testing.expectEqual(bits[i], decoded[i]);
}

test "qpsk modulate-demodulate" {
    const bits = [_]u8{ 1, 0, 0, 1 };
    var re: [2]f64 = undefined;
    var im: [2]f64 = undefined;
    qpskModulate(&bits, &re, &im, 2);
    var decoded: [4]u8 = undefined;
    qpskDemodulate(&re, &im, &decoded, 2);
    for (0..4) |i| try testing.expectEqual(bits[i], decoded[i]);
}

test "ofdm modulate-demodulate roundtrip" {
    const n = 4;
    const sym_re = [_]f64{ 1, -1, 1, -1 };
    const sym_im = [_]f64{ 0, 0, 0, 0 };
    var time_re: [n]f64 = undefined;
    var time_im: [n]f64 = undefined;
    ofdmModulate(&sym_re, &sym_im, &time_re, &time_im, n);

    var rec_re: [n]f64 = undefined;
    var rec_im: [n]f64 = undefined;
    ofdmDemodulate(&time_re, &time_im, &rec_re, &rec_im, n);

    for (0..n) |i| {
        try testing.expectApproxEqAbs(rec_re[i], sym_re[i], 1e-10);
    }
}

test "hamming 7,4 encode-decode" {
    const data = [4]u8{ 1, 0, 1, 1 };
    const encoded = hamming74Encode(data);
    const decoded = hamming74Decode(encoded);
    for (0..4) |i| try testing.expectEqual(data[i], decoded[i]);
}

test "hamming 7,4 single error correction" {
    const data = [4]u8{ 1, 0, 1, 1 };
    var encoded = hamming74Encode(data);
    encoded[3] ^= 1; // flip one bit
    const decoded = hamming74Decode(encoded);
    for (0..4) |i| try testing.expectEqual(data[i], decoded[i]);
}

test "bit error rate" {
    const tx = [_]u8{ 1, 0, 1, 1, 0, 0, 1, 0, 1, 1 };
    const rx = [_]u8{ 1, 0, 1, 0, 0, 0, 1, 0, 1, 1 }; // 1 error
    try testing.expectApproxEqAbs(bitErrorRate(&tx, &rx, 10), 0.1, 1e-10);
}

test "crc32" {
    const data = [_]u8{ 'h', 'e', 'l', 'l', 'o' };
    const crc = crc32(&data, 5);
    try testing.expect(crc != 0);
    // Same data should give same CRC
    try testing.expectEqual(crc, crc32(&data, 5));
}

test "convolutional encode" {
    const input = [_]u8{ 1, 0, 1 };
    var output: [6]u8 = undefined;
    convolutionalEncode(&input, &output, 3);
    // Just verify it produces valid binary output
    for (output) |b| try testing.expect(b <= 1);
}
