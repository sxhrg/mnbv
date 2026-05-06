const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Conv2D — 2D Convolution Layer
// ═══════════════════════════════════════════════════════════════════

pub const Conv2D = struct {
    filters: []const f64,
    bias: []const f64,
    c_in: usize,
    c_out: usize,
    kh: usize,
    kw: usize,
    stride: usize,
    padding: usize,

    pub fn forward(self: Conv2D, input: []const f64, output: []f64, in_h: usize, in_w: usize) void {
        const out_h = (in_h + 2 * self.padding - self.kh) / self.stride + 1;
        const out_w = (in_w + 2 * self.padding - self.kw) / self.stride + 1;

        for (0..self.c_out) |oc| {
            for (0..out_h) |oh| {
                for (0..out_w) |ow| {
                    var sum: f64 = self.bias[oc];
                    for (0..self.c_in) |ic| {
                        for (0..self.kh) |fh| {
                            for (0..self.kw) |fw| {
                                const ih_signed: i64 = @as(i64, @intCast(oh * self.stride + fh)) - @as(i64, @intCast(self.padding));
                                const iw_signed: i64 = @as(i64, @intCast(ow * self.stride + fw)) - @as(i64, @intCast(self.padding));
                                if (ih_signed >= 0 and ih_signed < @as(i64, @intCast(in_h)) and
                                    iw_signed >= 0 and iw_signed < @as(i64, @intCast(in_w)))
                                {
                                    const ih: usize = @intCast(ih_signed);
                                    const iw: usize = @intCast(iw_signed);
                                    const in_idx = ic * in_h * in_w + ih * in_w + iw;
                                    const f_idx = oc * self.c_in * self.kh * self.kw + ic * self.kh * self.kw + fh * self.kw + fw;
                                    sum += input[in_idx] * self.filters[f_idx];
                                }
                            }
                        }
                    }
                    output[oc * out_h * out_w + oh * out_w + ow] = sum;
                }
            }
        }
    }
};

// ═══════════════════════════════════════════════════════════════════
// Activation functions
// ═══════════════════════════════════════════════════════════════════

pub fn sigmoid(x: f64) f64 {
    return 1.0 / (1.0 + @exp(-x));
}

pub fn tanh_act(x: f64) f64 {
    return math.tanh(x);
}

pub fn relu(x: f64) f64 {
    return @max(x, 0.0);
}

pub fn leakyRelu(x: f64, alpha: f64) f64 {
    return if (x > 0) x else alpha * x;
}

pub fn gelu(x: f64) f64 {
    const c = 0.7978845608; // sqrt(2/pi)
    return 0.5 * x * (1.0 + math.tanh(c * (x + 0.044715 * x * x * x)));
}

// ═══════════════════════════════════════════════════════════════════
// LSTM — Long Short-Term Memory Cell
// ═══════════════════════════════════════════════════════════════════

pub const LSTMCell = struct {
    input_size: usize,
    hidden_size: usize,
    // Weights: [4*hidden_size x (input_size + hidden_size)] for i,f,o,g gates
    weights: []const f64,
    bias: []const f64,

    pub fn forwardStep(
        self: LSTMCell,
        x: []const f64,
        h_prev: []const f64,
        c_prev: []const f64,
        h_out: []f64,
        c_out: []f64,
    ) void {
        const hs = self.hidden_size;
        const is = self.input_size;
        const total_in = is + hs;

        // Compute gates: i, f, o, g
        var gates: [256]f64 = undefined; // max 4*64 hidden
        for (0..4 * hs) |g| {
            var sum: f64 = self.bias[g];
            for (0..is) |j| {
                sum += self.weights[g * total_in + j] * x[j];
            }
            for (0..hs) |j| {
                sum += self.weights[g * total_in + is + j] * h_prev[j];
            }
            gates[g] = sum;
        }

        for (0..hs) |i| {
            const ig = sigmoid(gates[i]); // input gate
            const fg = sigmoid(gates[hs + i]); // forget gate
            const og = sigmoid(gates[2 * hs + i]); // output gate
            const gg = math.tanh(gates[3 * hs + i]); // cell gate

            c_out[i] = fg * c_prev[i] + ig * gg;
            h_out[i] = og * math.tanh(c_out[i]);
        }
    }
};

// ═══════════════════════════════════════════════════════════════════
// Scaled Dot-Product Attention
// ═══════════════════════════════════════════════════════════════════

pub fn softmaxRow(row: []f64) void {
    var max_val: f64 = -math.inf(f64);
    for (row) |v| {
        if (v > max_val) max_val = v;
    }
    var sum: f64 = 0;
    for (row) |*v| {
        v.* = @exp(v.* - max_val);
        sum += v.*;
    }
    for (row) |*v| {
        v.* /= sum;
    }
}

pub fn scaledDotProductAttention(
    Q: []const f64,
    K: []const f64,
    V: []const f64,
    output: []f64,
    seq_len: usize,
    d_k: usize,
) void {
    const scale = 1.0 / @sqrt(@as(f64, @floatFromInt(d_k)));

    // scores = Q * K^T / sqrt(d_k)
    var scores: [64 * 64]f64 = undefined; // max seq_len=64
    for (0..seq_len) |i| {
        for (0..seq_len) |j| {
            var dot: f64 = 0;
            for (0..d_k) |k| {
                dot += Q[i * d_k + k] * K[j * d_k + k];
            }
            scores[i * seq_len + j] = dot * scale;
        }
        softmaxRow(scores[i * seq_len .. i * seq_len + seq_len]);
    }

    // output = scores * V
    for (0..seq_len) |i| {
        for (0..d_k) |j| {
            var sum: f64 = 0;
            for (0..seq_len) |k| {
                sum += scores[i * seq_len + k] * V[k * d_k + j];
            }
            output[i * d_k + j] = sum;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Batch Normalization
// ═══════════════════════════════════════════════════════════════════

pub const BatchNorm = struct {
    gamma: []const f64,
    beta: []const f64,
    eps: f64,
    num_features: usize,

    pub fn forward(self: BatchNorm, input: []const f64, output: []f64, batch_size: usize) void {
        const nf = self.num_features;
        for (0..nf) |f| {
            // Compute mean
            var mean: f64 = 0;
            for (0..batch_size) |b| {
                mean += input[b * nf + f];
            }
            mean /= @as(f64, @floatFromInt(batch_size));

            // Compute variance
            var variance: f64 = 0;
            for (0..batch_size) |b| {
                const diff = input[b * nf + f] - mean;
                variance += diff * diff;
            }
            variance /= @as(f64, @floatFromInt(batch_size));

            // Normalize
            const inv_std = 1.0 / @sqrt(variance + self.eps);
            for (0..batch_size) |b| {
                const idx = b * nf + f;
                output[idx] = self.gamma[f] * (input[idx] - mean) * inv_std + self.beta[f];
            }
        }
    }
};

// ═══════════════════════════════════════════════════════════════════
// Pooling Layers
// ═══════════════════════════════════════════════════════════════════

pub fn maxPool2D(input: []const f64, output: []f64, h: usize, w: usize) void {
    const oh = h / 2;
    const ow = w / 2;
    for (0..oh) |i| {
        for (0..ow) |j| {
            const r = i * 2;
            const c = j * 2;
            var max_val = input[r * w + c];
            if (input[r * w + c + 1] > max_val) max_val = input[r * w + c + 1];
            if (input[(r + 1) * w + c] > max_val) max_val = input[(r + 1) * w + c];
            if (input[(r + 1) * w + c + 1] > max_val) max_val = input[(r + 1) * w + c + 1];
            output[i * ow + j] = max_val;
        }
    }
}

pub fn avgPool2D(input: []const f64, output: []f64, h: usize, w: usize) void {
    const oh = h / 2;
    const ow = w / 2;
    for (0..oh) |i| {
        for (0..ow) |j| {
            const r = i * 2;
            const c = j * 2;
            const sum = input[r * w + c] + input[r * w + c + 1] +
                input[(r + 1) * w + c] + input[(r + 1) * w + c + 1];
            output[i * ow + j] = sum / 4.0;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Layer Normalization
// ═══════════════════════════════════════════════════════════════════

pub fn layerNorm(input: []const f64, output: []f64, gamma: []const f64, beta: []const f64, n: usize, eps: f64) void {
    var mean: f64 = 0;
    for (0..n) |i| mean += input[i];
    mean /= @as(f64, @floatFromInt(n));

    var variance: f64 = 0;
    for (0..n) |i| {
        const d = input[i] - mean;
        variance += d * d;
    }
    variance /= @as(f64, @floatFromInt(n));

    const inv_std = 1.0 / @sqrt(variance + eps);
    for (0..n) |i| {
        output[i] = gamma[i] * (input[i] - mean) * inv_std + beta[i];
    }
}

// ═══════════════════════════════════════════════════════════════════
// Dropout (deterministic for reproducibility)
// ═══════════════════════════════════════════════════════════════════

pub fn dropout(input: []const f64, output: []f64, mask: []const bool, p: f64) void {
    const scale = 1.0 / (1.0 - p);
    for (input, 0..) |v, i| {
        output[i] = if (mask[i]) v * scale else 0.0;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Embedding Layer
// ═══════════════════════════════════════════════════════════════════

pub fn embedding(indices: []const usize, weights: []const f64, output: []f64, dim: usize) void {
    for (indices, 0..) |idx, i| {
        for (0..dim) |d| {
            output[i * dim + d] = weights[idx * dim + d];
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Cross-Entropy Loss
// ═══════════════════════════════════════════════════════════════════

pub fn crossEntropyLoss(logits: []const f64, target: usize, num_classes: usize) f64 {
    // Softmax + NLL
    var max_val: f64 = -math.inf(f64);
    for (0..num_classes) |i| {
        if (logits[i] > max_val) max_val = logits[i];
    }
    var log_sum_exp: f64 = 0;
    for (0..num_classes) |i| {
        log_sum_exp += @exp(logits[i] - max_val);
    }
    log_sum_exp = max_val + @log(log_sum_exp);
    return -(logits[target] - log_sum_exp);
}

pub fn mseLoss(pred: []const f64, target: []const f64, n: usize) f64 {
    var sum: f64 = 0;
    for (0..n) |i| {
        const d = pred[i] - target[i];
        sum += d * d;
    }
    return sum / @as(f64, @floatFromInt(n));
}

// ═══════════════════════════════════════════════════════════════════
// Linear (Dense) Layer
// ═══════════════════════════════════════════════════════════════════

pub fn linearForward(input: []const f64, weights: []const f64, bias: []const f64, output: []f64, in_features: usize, out_features: usize) void {
    for (0..out_features) |o| {
        var sum: f64 = bias[o];
        for (0..in_features) |i| {
            sum += weights[o * in_features + i] * input[i];
        }
        output[o] = sum;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Positional Encoding (Transformer)
// ═══════════════════════════════════════════════════════════════════

pub fn positionalEncoding(output: []f64, seq_len: usize, d_model: usize) void {
    for (0..seq_len) |pos| {
        for (0..d_model / 2) |i| {
            const angle = @as(f64, @floatFromInt(pos)) / math.pow(f64, 10000.0, 2.0 * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(d_model)));
            output[pos * d_model + 2 * i] = @sin(angle);
            output[pos * d_model + 2 * i + 1] = @cos(angle);
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "sigmoid" {
    try testing.expectApproxEqAbs(sigmoid(0.0), 0.5, 1e-10);
    try testing.expect(sigmoid(10.0) > 0.999);
    try testing.expect(sigmoid(-10.0) < 0.001);
}

test "relu" {
    try testing.expectApproxEqAbs(relu(5.0), 5.0, 1e-10);
    try testing.expectApproxEqAbs(relu(-3.0), 0.0, 1e-10);
}

test "gelu" {
    try testing.expectApproxEqAbs(gelu(0.0), 0.0, 1e-6);
    try testing.expect(gelu(2.0) > 1.9);
}

test "softmax" {
    var row = [_]f64{ 1.0, 2.0, 3.0 };
    softmaxRow(&row);
    var sum: f64 = 0;
    for (row) |v| sum += v;
    try testing.expectApproxEqAbs(sum, 1.0, 1e-10);
    try testing.expect(row[2] > row[1]);
    try testing.expect(row[1] > row[0]);
}

test "maxPool2D" {
    const input = [_]f64{
        1, 3, 2, 4,
        5, 6, 7, 8,
        9, 2, 3, 1,
        4, 8, 6, 5,
    };
    var output: [4]f64 = undefined;
    maxPool2D(&input, &output, 4, 4);
    try testing.expectApproxEqAbs(output[0], 6.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 8.0, 1e-10);
    try testing.expectApproxEqAbs(output[2], 9.0, 1e-10);
    try testing.expectApproxEqAbs(output[3], 6.0, 1e-10);
}

test "avgPool2D" {
    const input = [_]f64{
        1, 3, 2, 4,
        5, 7, 6, 8,
        9, 1, 3, 5,
        3, 7, 5, 7,
    };
    var output: [4]f64 = undefined;
    avgPool2D(&input, &output, 4, 4);
    try testing.expectApproxEqAbs(output[0], 4.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 5.0, 1e-10);
}

test "crossEntropyLoss" {
    const logits = [_]f64{ 2.0, 1.0, 0.1 };
    const loss = crossEntropyLoss(&logits, 0, 3);
    try testing.expect(loss > 0.0);
    try testing.expect(loss < 2.0);
}

test "mseLoss" {
    const pred = [_]f64{ 1.0, 2.0, 3.0 };
    const target = [_]f64{ 1.0, 2.0, 3.0 };
    try testing.expectApproxEqAbs(mseLoss(&pred, &target, 3), 0.0, 1e-10);
}

test "linearForward" {
    const input = [_]f64{ 1.0, 2.0 };
    const weights = [_]f64{ 1.0, 0.0, 0.0, 1.0, 1.0, 1.0 };
    const bias = [_]f64{ 0.0, 0.0, 0.0 };
    var output: [3]f64 = undefined;
    linearForward(&input, &weights, &bias, &output, 2, 3);
    try testing.expectApproxEqAbs(output[0], 1.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 2.0, 1e-10);
    try testing.expectApproxEqAbs(output[2], 3.0, 1e-10);
}

test "batchNorm" {
    const gamma = [_]f64{ 1.0, 1.0 };
    const beta = [_]f64{ 0.0, 0.0 };
    const bn = BatchNorm{ .gamma = &gamma, .beta = &beta, .eps = 1e-5, .num_features = 2 };
    const input = [_]f64{ 1.0, 2.0, 3.0, 4.0 };
    var output: [4]f64 = undefined;
    bn.forward(&input, &output, 2);
    // After normalization, mean should be ~0
    const mean0 = (output[0] + output[2]) / 2.0;
    try testing.expectApproxEqAbs(mean0, 0.0, 1e-5);
}

test "layerNorm" {
    const input = [_]f64{ 1.0, 2.0, 3.0, 4.0 };
    const gamma = [_]f64{ 1.0, 1.0, 1.0, 1.0 };
    const beta = [_]f64{ 0.0, 0.0, 0.0, 0.0 };
    var output: [4]f64 = undefined;
    layerNorm(&input, &output, &gamma, &beta, 4, 1e-5);
    var mean: f64 = 0;
    for (output) |v| mean += v;
    mean /= 4.0;
    try testing.expectApproxEqAbs(mean, 0.0, 1e-5);
}

test "embedding" {
    const weights = [_]f64{ 0.1, 0.2, 0.3, 0.4, 0.5, 0.6 }; // 3 tokens, dim=2
    const indices = [_]usize{ 2, 0 };
    var output: [4]f64 = undefined;
    embedding(&indices, &weights, &output, 2);
    try testing.expectApproxEqAbs(output[0], 0.5, 1e-10);
    try testing.expectApproxEqAbs(output[1], 0.6, 1e-10);
    try testing.expectApproxEqAbs(output[2], 0.1, 1e-10);
}

test "scaledDotProductAttention" {
    // 2 tokens, d_k=2
    const Q = [_]f64{ 1, 0, 0, 1 };
    const K = [_]f64{ 1, 0, 0, 1 };
    const V = [_]f64{ 1, 2, 3, 4 };
    var output: [4]f64 = undefined;
    scaledDotProductAttention(&Q, &K, &V, &output, 2, 2);
    // Each output should be a weighted combination of V rows
    try testing.expect(output[0] > 0);
    try testing.expect(output[1] > 0);
}

test "conv2d_identity" {
    // 1x1 identity filter on 1-channel 3x3 input
    const filters = [_]f64{1.0};
    const bias = [_]f64{0.0};
    const conv = Conv2D{
        .filters = &filters,
        .bias = &bias,
        .c_in = 1,
        .c_out = 1,
        .kh = 1,
        .kw = 1,
        .stride = 1,
        .padding = 0,
    };
    const input = [_]f64{ 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    var output: [9]f64 = undefined;
    conv.forward(&input, &output, 3, 3);
    try testing.expectApproxEqAbs(output[4], 5.0, 1e-10);
}

test "positionalEncoding" {
    var pe: [8]f64 = undefined;
    positionalEncoding(&pe, 2, 4);
    // pos=0 should have sin(0)=0, cos(0)=1
    try testing.expectApproxEqAbs(pe[0], 0.0, 1e-6);
    try testing.expectApproxEqAbs(pe[1], 1.0, 1e-6);
}
