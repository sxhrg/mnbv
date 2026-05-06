//! Autograd engine for HaLa.
//! Tape-based reverse-mode automatic differentiation.

const std = @import("std");
const Allocator = std.mem.Allocator;
const ArrayList = std.ArrayList;
const math = std.math;

pub const SimpleRng = struct {
    state: u64,
    pub fn init(seed: u64) SimpleRng {
        return .{ .state = if (seed == 0) 0xDEADBEEFCAFE else seed };
    }
    pub fn nextU64(self: *SimpleRng) u64 {
        var x = self.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        self.state = x;
        return x;
    }
    pub fn nextFloat(self: *SimpleRng) f64 {
        const v = self.nextU64();
        return @as(f64, @floatFromInt(v >> 11)) / @as(f64, @floatFromInt(@as(u64, 1) << 53));
    }
    pub fn nextNormal(self: *SimpleRng) f64 {
        var u1 = self.nextFloat();
        while (u1 < 1e-30) { u1 = self.nextFloat(); }
        const u2 = self.nextFloat();
        return @sqrt(-2.0 * @log(u1)) * @cos(2.0 * math.pi * u2);
    }
};

pub fn xavierUniform(data: []f64, fan_in: u32, fan_out: u32, rng: *SimpleRng) void {
    const limit = @sqrt(6.0 / @as(f64, @floatFromInt(fan_in + fan_out)));
    for (data) |*d| { d.* = (rng.nextFloat() * 2.0 - 1.0) * limit; }
}

pub fn heNormal(data: []f64, fan_in: u32, rng: *SimpleRng) void {
    const stddev = @sqrt(2.0 / @as(f64, @floatFromInt(fan_in)));
    for (data) |*d| { d.* = rng.nextNormal() * stddev; }
}

pub const Var = struct {
    data: []f64,
    grad: ?[]f64,
    shape: [4]u32,
    ndim: u32,
    size: u32,
    requires_grad: bool,
    tape_idx: ?u32,
    allocator: Allocator,

    pub fn init(allocator: Allocator, data_slice: []const f64, shape: []const u32, requires_grad: bool) !Var {
        var s: [4]u32 = .{ 1, 1, 1, 1 };
        var total: u32 = 1;
        const ndim: u32 = @intCast(shape.len);
        for (shape, 0..) |dim, i| { s[i] = dim; total *= dim; }
        const data = try allocator.alloc(f64, total);
        if (data_slice.len > 0) {
            const cl = @min(data_slice.len, total);
            @memcpy(data[0..cl], data_slice[0..cl]);
        } else { @memset(data, 0.0); }
        var grad_buf: ?[]f64 = null;
        if (requires_grad) { grad_buf = try allocator.alloc(f64, total); @memset(grad_buf.?, 0.0); }
        return .{ .data = data, .grad = grad_buf, .shape = s, .ndim = ndim, .size = total, .requires_grad = requires_grad, .tape_idx = null, .allocator = allocator };
    }

    pub fn deinit(self: *Var) void {
        self.allocator.free(self.data);
        if (self.grad) |g| self.allocator.free(g);
        self.grad = null;
    }

    pub fn zeroGrad(self: *Var) void {
        if (self.grad) |g| @memset(g, 0.0);
    }
};

pub const OpType = enum { add, mul, matmul, relu, sigmoid, tanh_op, softmax, mse_loss, cross_entropy, sum_op, scale, neg };

pub const TapeEntry = struct {
    op: OpType,
    inputs: [2]?u32,
    output: u32,
    cached_data: ?[]f64,
};

pub const Tape = struct {
    entries: ArrayList(TapeEntry),
    vars: ArrayList(*Var),
    allocator: Allocator,

    pub fn init(allocator: Allocator) Tape {
        return .{ .entries = ArrayList(TapeEntry).init(allocator), .vars = ArrayList(*Var).init(allocator), .allocator = allocator };
    }

    pub fn deinit(self: *Tape) void {
        for (self.entries.items) |*e| { if (e.cached_data) |cd| self.allocator.free(cd); }
        self.entries.deinit();
        self.vars.deinit();
    }

    pub fn registerVar(self: *Tape, v: *Var) !void {
        const idx: u32 = @intCast(self.vars.items.len);
        v.tape_idx = idx;
        try self.vars.append(v);
    }

    fn makeOut(self: *Tape, shape: []const u32) !*Var {
        const v = try self.allocator.create(Var);
        v.* = try Var.init(self.allocator, &[_]f64{}, shape, true);
        try self.registerVar(v);
        return v;
    }

    fn rec(self: *Tape, op: OpType, in0: ?u32, in1: ?u32, out: u32, cached: ?[]f64) !void {
        try self.entries.append(.{ .op = op, .inputs = .{ in0, in1 }, .output = out, .cached_data = cached });
    }

    pub fn addOp(self: *Tape, a: *Var, b: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        for (out.data, 0..) |*d, i| d.* = a.data[i] + b.data[i];
        try self.rec(.add, a.tape_idx, b.tape_idx, out.tape_idx.?, null);
        return out;
    }

    pub fn mulOp(self: *Tape, a: *Var, b: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        for (out.data, 0..) |*d, i| d.* = a.data[i] * b.data[i];
        try self.rec(.mul, a.tape_idx, b.tape_idx, out.tape_idx.?, null);
        return out;
    }

    pub fn matmulOp(self: *Tape, a: *Var, b: *Var) !*Var {
        const M = a.shape[0]; const K = a.shape[1]; const N = b.shape[1];
        const shape = [_]u32{ M, N };
        const out = try self.makeOut(&shape);
        for (0..M) |mi| { for (0..N) |ni| {
            var s: f64 = 0.0;
            for (0..K) |ki| { s += a.data[mi * K + ki] * b.data[ki * N + ni]; }
            out.data[mi * N + ni] = s;
        } }
        try self.rec(.matmul, a.tape_idx, b.tape_idx, out.tape_idx.?, null);
        return out;
    }

    pub fn reluOp(self: *Tape, a: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        const cached = try self.allocator.alloc(f64, a.size);
        @memcpy(cached, a.data);
        for (out.data, 0..) |*d, i| d.* = @max(0.0, a.data[i]);
        try self.rec(.relu, a.tape_idx, null, out.tape_idx.?, cached);
        return out;
    }

    pub fn sigmoidOp(self: *Tape, a: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        const cached = try self.allocator.alloc(f64, a.size);
        for (out.data, 0..) |*d, i| {
            const s = 1.0 / (1.0 + @exp(-a.data[i]));
            d.* = s; cached[i] = s;
        }
        try self.rec(.sigmoid, a.tape_idx, null, out.tape_idx.?, cached);
        return out;
    }

    pub fn tanhOp(self: *Tape, a: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        const cached = try self.allocator.alloc(f64, a.size);
        for (out.data, 0..) |*d, i| {
            const t = math.tanh(a.data[i]);
            d.* = t; cached[i] = t;
        }
        try self.rec(.tanh_op, a.tape_idx, null, out.tape_idx.?, cached);
        return out;
    }

    pub fn softmaxOp(self: *Tape, a: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        const cached = try self.allocator.alloc(f64, a.size);
        var mx: f64 = -math.inf(f64);
        for (a.data) |v| mx = @max(mx, v);
        var se: f64 = 0.0;
        for (out.data, 0..) |*d, i| { d.* = @exp(a.data[i] - mx); se += d.*; }
        for (out.data, 0..) |*d, i| { d.* /= se; cached[i] = d.*; }
        try self.rec(.softmax, a.tape_idx, null, out.tape_idx.?, cached);
        return out;
    }

    pub fn mseLoss(self: *Tape, pred: *Var, tgt: *Var) !*Var {
        const shape = [_]u32{1};
        const out = try self.makeOut(&shape);
        const cached = try self.allocator.alloc(f64, pred.size);
        var total: f64 = 0.0;
        const n_f: f64 = @floatFromInt(pred.size);
        for (0..pred.size) |i| { const diff = pred.data[i] - tgt.data[i]; cached[i] = diff; total += diff * diff; }
        out.data[0] = total / n_f;
        try self.rec(.mse_loss, pred.tape_idx, tgt.tape_idx, out.tape_idx.?, cached);
        return out;
    }

    pub fn crossEntropyLoss(self: *Tape, logits: *Var, targets: *Var) !*Var {
        const batch = logits.shape[0]; const classes = logits.shape[1];
        const shape = [_]u32{1};
        const out = try self.makeOut(&shape);
        const probs = try self.allocator.alloc(f64, logits.size);
        var loss: f64 = 0.0;
        const bf: f64 = @floatFromInt(batch);
        for (0..batch) |bi| {
            var mx: f64 = -math.inf(f64);
            for (0..classes) |ci| mx = @max(mx, logits.data[bi * classes + ci]);
            var se: f64 = 0.0;
            for (0..classes) |ci| { probs[bi * classes + ci] = @exp(logits.data[bi * classes + ci] - mx); se += probs[bi * classes + ci]; }
            for (0..classes) |ci| probs[bi * classes + ci] /= se;
            const tc: usize = @intFromFloat(targets.data[bi]);
            loss -= @log(@max(probs[bi * classes + tc], 1e-12));
        }
        out.data[0] = loss / bf;
        try self.rec(.cross_entropy, logits.tape_idx, targets.tape_idx, out.tape_idx.?, probs);
        return out;
    }

    pub fn sumOp(self: *Tape, a: *Var) !*Var {
        const shape = [_]u32{1};
        const out = try self.makeOut(&shape);
        var s: f64 = 0.0;
        for (a.data) |v| s += v;
        out.data[0] = s;
        try self.rec(.sum_op, a.tape_idx, null, out.tape_idx.?, null);
        return out;
    }

    pub fn scaleOp(self: *Tape, a: *Var, scalar: f64) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        for (out.data, 0..) |*d, i| d.* = a.data[i] * scalar;
        const cached = try self.allocator.alloc(f64, 1);
        cached[0] = scalar;
        try self.rec(.scale, a.tape_idx, null, out.tape_idx.?, cached);
        return out;
    }

    pub fn negOp(self: *Tape, a: *Var) !*Var {
        const out = try self.makeOut(a.shape[0..a.ndim]);
        for (out.data, 0..) |*d, i| d.* = -a.data[i];
        try self.rec(.neg, a.tape_idx, null, out.tape_idx.?, null);
        return out;
    }

    // ---- Backward pass ----

    fn ensureGrad(self: *Tape, v: *Var) !void {
        if (v.grad == null) {
            v.grad = try self.allocator.alloc(f64, v.size);
            @memset(v.grad.?, 0.0);
        }
    }

    pub fn backward(self: *Tape, loss: *Var) !void {
        try self.ensureGrad(loss);
        @memset(loss.grad.?, 1.0);
        var i: usize = self.entries.items.len;
        while (i > 0) {
            i -= 1;
            const e = self.entries.items[i];
            const ov = self.vars.items[e.output];
            const og = ov.grad orelse continue;
            switch (e.op) {
                .add => {
                    if (e.inputs[0]) |i0| { const a = self.vars.items[i0]; if (a.requires_grad) { try self.ensureGrad(a); for (a.grad.?, 0..) |*g, j| g.* += og[j]; } }
                    if (e.inputs[1]) |i1| { const b = self.vars.items[i1]; if (b.requires_grad) { try self.ensureGrad(b); for (b.grad.?, 0..) |*g, j| g.* += og[j]; } }
                },
                .mul => {
                    const a = self.vars.items[e.inputs[0].?]; const b = self.vars.items[e.inputs[1].?];
                    if (a.requires_grad) { try self.ensureGrad(a); for (a.grad.?, 0..) |*g, j| g.* += og[j] * b.data[j]; }
                    if (b.requires_grad) { try self.ensureGrad(b); for (b.grad.?, 0..) |*g, j| g.* += og[j] * a.data[j]; }
                },
                .matmul => {
                    const a = self.vars.items[e.inputs[0].?]; const b = self.vars.items[e.inputs[1].?];
                    const M = a.shape[0]; const K = a.shape[1]; const N = b.shape[1];
                    if (a.requires_grad) {
                        try self.ensureGrad(a);
                        for (0..M) |mi| { for (0..K) |ki| {
                            var s: f64 = 0.0;
                            for (0..N) |ni| { s += og[mi * N + ni] * b.data[ki * N + ni]; }
                            a.grad.?[mi * K + ki] += s;
                        } }
                    }
                    if (b.requires_grad) {
                        try self.ensureGrad(b);
                        for (0..K) |ki| { for (0..N) |ni| {
                            var s: f64 = 0.0;
                            for (0..M) |mi| { s += a.data[mi * K + ki] * og[mi * N + ni]; }
                            b.grad.?[ki * N + ni] += s;
                        } }
                    }
                },
                .relu => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); const inp = e.cached_data.?; for (a.grad.?, 0..) |*g, j| { g.* += if (inp[j] > 0.0) og[j] else 0.0; } }
                },
                .sigmoid => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); const sig = e.cached_data.?; for (a.grad.?, 0..) |*g, j| { g.* += og[j] * sig[j] * (1.0 - sig[j]); } }
                },
                .tanh_op => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); const th = e.cached_data.?; for (a.grad.?, 0..) |*g, j| { g.* += og[j] * (1.0 - th[j] * th[j]); } }
                },
                .softmax => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) {
                        try self.ensureGrad(a); const sm = e.cached_data.?; const n = a.size;
                        for (0..n) |j| { var dot: f64 = 0.0; for (0..n) |k| { dot += og[k] * sm[k]; } a.grad.?[j] += sm[j] * (og[j] - dot); }
                    }
                },
                .mse_loss => {
                    const pred = self.vars.items[e.inputs[0].?];
                    const diff = e.cached_data.?; const nf: f64 = @floatFromInt(pred.size);
                    if (pred.requires_grad) { try self.ensureGrad(pred); for (pred.grad.?, 0..) |*g, j| { g.* += og[0] * 2.0 * diff[j] / nf; } }
                },
                .cross_entropy => {
                    const lv = self.vars.items[e.inputs[0].?]; const tv = self.vars.items[e.inputs[1].?];
                    const probs = e.cached_data.?;
                    if (lv.requires_grad) {
                        try self.ensureGrad(lv);
                        const batch = lv.shape[0]; const classes = lv.shape[1]; const bf: f64 = @floatFromInt(batch);
                        for (0..batch) |bi| {
                            const tc: usize = @intFromFloat(tv.data[bi]);
                            for (0..classes) |ci| {
                                const ind: f64 = if (ci == tc) 1.0 else 0.0;
                                lv.grad.?[bi * classes + ci] += og[0] * (probs[bi * classes + ci] - ind) / bf;
                            }
                        }
                    }
                },
                .sum_op => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); for (a.grad.?) |*g| g.* += og[0]; }
                },
                .scale => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); const sc = e.cached_data.?[0]; for (a.grad.?, 0..) |*g, j| g.* += og[j] * sc; }
                },
                .neg => {
                    const a = self.vars.items[e.inputs[0].?];
                    if (a.requires_grad) { try self.ensureGrad(a); for (a.grad.?, 0..) |*g, j| g.* += -og[j]; }
                },
            }
        }
    }
};

// ============================================================================
// SGD Optimizer
// ============================================================================

pub const SGD = struct {
    params: []*Var,
    lr: f64,
    momentum: f64,
    velocities: [][]f64,
    allocator: Allocator,

    pub fn init(allocator: Allocator, params: []*Var, lr: f64, momentum: f64) !SGD {
        const vels = try allocator.alloc([]f64, params.len);
        for (params, 0..) |p, i| {
            vels[i] = try allocator.alloc(f64, p.size);
            @memset(vels[i], 0.0);
        }
        return .{ .params = params, .lr = lr, .momentum = momentum, .velocities = vels, .allocator = allocator };
    }

    pub fn deinit(self: *SGD) void {
        for (self.velocities) |v| self.allocator.free(v);
        self.allocator.free(self.velocities);
    }

    pub fn step(self: *SGD) void {
        for (self.params, 0..) |p, pi| {
            if (p.grad) |g| {
                for (p.data, 0..) |*d, j| {
                    self.velocities[pi][j] = self.momentum * self.velocities[pi][j] + g[j];
                    d.* -= self.lr * self.velocities[pi][j];
                }
            }
        }
    }

    pub fn zeroGrad(self: *SGD) void {
        for (self.params) |p| p.zeroGrad();
    }
};

// ============================================================================
// Adam Optimizer
// ============================================================================

pub const Adam = struct {
    params: []*Var,
    lr: f64,
    beta1: f64,
    beta2: f64,
    eps: f64,
    m: [][]f64,
    v: [][]f64,
    t: u64,
    allocator: Allocator,

    pub fn init(allocator: Allocator, params: []*Var, lr: f64) !Adam {
        const m = try allocator.alloc([]f64, params.len);
        const v = try allocator.alloc([]f64, params.len);
        for (params, 0..) |p, i| {
            m[i] = try allocator.alloc(f64, p.size); @memset(m[i], 0.0);
            v[i] = try allocator.alloc(f64, p.size); @memset(v[i], 0.0);
        }
        return .{ .params = params, .lr = lr, .beta1 = 0.9, .beta2 = 0.999, .eps = 1e-8, .m = m, .v = v, .t = 0, .allocator = allocator };
    }

    pub fn deinit(self: *Adam) void {
        for (self.m) |mi| self.allocator.free(mi);
        for (self.v) |vi| self.allocator.free(vi);
        self.allocator.free(self.m);
        self.allocator.free(self.v);
    }

    pub fn step(self: *Adam) void {
        self.t += 1;
        const t_f: f64 = @floatFromInt(self.t);
        const bc1 = 1.0 - math.pow(self.beta1, t_f);
        const bc2 = 1.0 - math.pow(self.beta2, t_f);
        for (self.params, 0..) |p, pi| {
            if (p.grad) |g| {
                for (p.data, 0..) |*d, j| {
                    self.m[pi][j] = self.beta1 * self.m[pi][j] + (1.0 - self.beta1) * g[j];
                    self.v[pi][j] = self.beta2 * self.v[pi][j] + (1.0 - self.beta2) * g[j] * g[j];
                    const mh = self.m[pi][j] / bc1;
                    const vh = self.v[pi][j] / bc2;
                    d.* -= self.lr * mh / (@sqrt(vh) + self.eps);
                }
            }
        }
    }

    pub fn zeroGrad(self: *Adam) void {
        for (self.params) |p| p.zeroGrad();
    }
};

// ============================================================================
// Linear Layer helper
// ============================================================================

pub const Linear = struct {
    weight: *Var,
    bias: *Var,
    in_features: u32,
    out_features: u32,

    pub fn init(allocator: Allocator, tape: *Tape, in_f: u32, out_f: u32, rng: *SimpleRng) !Linear {
        const w = try allocator.create(Var);
        const wshape = [_]u32{ in_f, out_f };
        w.* = try Var.init(allocator, &[_]f64{}, &wshape, true);
        xavierUniform(w.data, in_f, out_f, rng);
        try tape.registerVar(w);

        const b = try allocator.create(Var);
        const bshape = [_]u32{out_f};
        b.* = try Var.init(allocator, &[_]f64{}, &bshape, true);
        @memset(b.data, 0.0);
        try tape.registerVar(b);

        return .{ .weight = w, .in_features = in_f, .out_features = out_f, .bias = b };
    }

    pub fn forward(self: *const Linear, tape: *Tape, input: *Var) !*Var {
        // input: [batch, in_f], weight: [in_f, out_f] -> [batch, out_f]
        var out = try tape.matmulOp(input, self.weight);
        // broadcast-add bias
        const batch = input.shape[0];
        for (0..batch) |bi| {
            for (0..self.out_features) |fi| {
                out.data[bi * self.out_features + fi] += self.bias.data[fi];
            }
        }
        return out;
    }

    pub fn params(self: *const Linear) [2]*Var {
        return .{ self.weight, self.bias };
    }
};
