//! HaLa N-Dimensional Tensor Engine
//!
//! Dense, strided N-dimensional array with zero-cost dtype specialization.
//! Uses SIMD for contiguous data paths, scalar stride arithmetic otherwise.

const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;

pub const MAX_NDIM: usize = 32;

pub const Flags = struct {
    pub const C_CONTIGUOUS: u32 = 0x01;
    pub const WRITEABLE: u32 = 0x02;
    pub const OWNS_DATA: u32 = 0x04;
};

pub fn Tensor(comptime T: type) type {
    return struct {
        data: []T,
        shape: [MAX_NDIM]i64,
        strides: [MAX_NDIM]i64,
        ndim: usize,
        size: usize,
        owns_data: bool,
        allocator: Allocator,

        const Self = @This();

        // ── Internal helpers ──

        fn computeSize(shape: []const i64) usize {
            var s: usize = 1;
            for (shape) |d| s *= @intCast(@as(u64, @bitCast(d)));
            return s;
        }

        fn computeStrides(ndim: usize, shape: [MAX_NDIM]i64) [MAX_NDIM]i64 {
            var st: [MAX_NDIM]i64 = [_]i64{0} ** MAX_NDIM;
            if (ndim == 0) return st;
            st[ndim - 1] = 1;
            var i: usize = ndim - 1;
            while (i > 0) {
                i -= 1;
                st[i] = st[i + 1] * shape[i + 1];
            }
            return st;
        }

        fn makeShape(dims: []const i64) [MAX_NDIM]i64 {
            var shape: [MAX_NDIM]i64 = [_]i64{0} ** MAX_NDIM;
            for (dims, 0..) |d, i| shape[i] = d;
            return shape;
        }

        fn flatIndex(self: *const Self, indices: []const i64) usize {
            var idx: i64 = 0;
            for (0..self.ndim) |i| idx += indices[i] * self.strides[i];
            return @intCast(@as(u64, @bitCast(idx)));
        }

        fn scalarOne() T {
            if (T == f32) return 1.0;
            if (T == f64) return 1.0;
            if (T == i32) return 1;
            if (T == i64) return 1;
            return @as(T, 1);
        }

        fn toFloat(v: usize) T {
            return @floatFromInt(v);
        }

        fn sign(v: i64) i64 {
            if (v > 0) return 1;
            if (v < 0) return -1;
            return 0;
        }

        // ── Lifecycle ──

        pub fn empty(allocator: Allocator, dims: []const i64) !Self {
            std.debug.assert(dims.len <= MAX_NDIM);
            const shape = makeShape(dims);
            const size = computeSize(dims);
            const strides = computeStrides(dims.len, shape);
            const data = try allocator.alloc(T, size);
            return Self{
                .data = data,
                .shape = shape,
                .strides = strides,
                .ndim = dims.len,
                .size = size,
                .owns_data = true,
                .allocator = allocator,
            };
        }

        pub fn zeros(allocator: Allocator, dims: []const i64) !Self {
            var t = try empty(allocator, dims);
            @memset(t.data, std.mem.zeroes(T));
            return t;
        }

        pub fn ones(allocator: Allocator, dims: []const i64) !Self {
            return full(allocator, dims, scalarOne());
        }

        pub fn full(allocator: Allocator, dims: []const i64, value: T) !Self {
            var t = try empty(allocator, dims);
            @memset(t.data, value);
            return t;
        }

        pub fn fromSlice(allocator: Allocator, src: []const T, dims: []const i64) !Self {
            const size = computeSize(dims);
            std.debug.assert(src.len == size);
            var t = try empty(allocator, dims);
            @memcpy(t.data, src);
            return t;
        }

        pub fn deinit(self: *Self) void {
            if (self.owns_data) self.allocator.free(self.data);
            self.* = undefined;
        }

        pub fn clone(self: *const Self, allocator: Allocator) !Self {
            var t = try empty(allocator, self.shape[0..self.ndim]);
            if (self.isContiguous()) {
                @memcpy(t.data, self.data);
            } else {
                for (0..self.size) |i| t.data[i] = self.atFlat(i);
            }
            return t;
        }

        // ── Views (no copy, shared data) ──

        pub fn reshape(self: *const Self, new_dims: []const i64) Self {
            std.debug.assert(self.isContiguous());
            std.debug.assert(computeSize(new_dims) == self.size);
            const shape = makeShape(new_dims);
            return Self{
                .data = self.data,
                .shape = shape,
                .strides = computeStrides(new_dims.len, shape),
                .ndim = new_dims.len,
                .size = self.size,
                .owns_data = false,
                .allocator = self.allocator,
            };
        }

        pub fn transpose(self: *const Self) Self {
            std.debug.assert(self.ndim >= 2);
            var result = self.*;
            result.owns_data = false;
            const a = self.ndim - 2;
            const b = self.ndim - 1;
            result.shape[a] = self.shape[b];
            result.shape[b] = self.shape[a];
            result.strides[a] = self.strides[b];
            result.strides[b] = self.strides[a];
            return result;
        }

        pub fn slice(self: *const Self, axis: usize, start_: i64, stop_: i64, step: i64) Self {
            std.debug.assert(axis < self.ndim and step != 0);
            const dim = self.shape[axis];
            const start = if (start_ < 0) start_ + dim else start_;
            const stop = if (stop_ < 0) stop_ + dim else stop_;
            const new_len = @divTrunc(stop - start + step - sign(step), step);
            var result = self.*;
            result.owns_data = false;
            result.shape[axis] = new_len;
            const offset: usize = @intCast(@as(u64, @bitCast(start * self.strides[axis])));
            result.data = self.data[offset..];
            result.strides[axis] = self.strides[axis] * step;
            result.size = 1;
            for (0..result.ndim) |i| result.size *= @intCast(@as(u64, @bitCast(result.shape[i])));
            return result;
        }

        pub fn squeeze(self: *const Self) Self {
            var result = self.*;
            result.owns_data = false;
            var nd: usize = 0;
            for (0..self.ndim) |i| {
                if (self.shape[i] != 1) {
                    result.shape[nd] = self.shape[i];
                    result.strides[nd] = self.strides[i];
                    nd += 1;
                }
            }
            if (nd == 0) { nd = 1; result.shape[0] = 1; result.strides[0] = 1; }
            result.ndim = nd;
            for (nd..MAX_NDIM) |i| { result.shape[i] = 0; result.strides[i] = 0; }
            return result;
        }

        // ── Data access ──

        pub fn get(self: *const Self, indices: []const i64) T {
            return self.data[self.flatIndex(indices)];
        }

        pub fn set(self: *Self, indices: []const i64, value: T) void {
            self.data[self.flatIndex(indices)] = value;
        }

        pub fn atFlat(self: *const Self, idx: usize) T {
            if (self.isContiguous()) return self.data[idx];
            var remaining = idx;
            var offset: usize = 0;
            var i: usize = self.ndim;
            while (i > 0) {
                i -= 1;
                const dim_size: usize = @intCast(@as(u64, @bitCast(self.shape[i])));
                const coord = remaining % dim_size;
                remaining /= dim_size;
                offset += coord * @as(usize, @intCast(@as(u64, @bitCast(self.strides[i]))));
            }
            return self.data[offset];
        }

        pub fn isContiguous(self: *const Self) bool {
            if (self.ndim == 0) return true;
            var expected: i64 = 1;
            var i: usize = self.ndim;
            while (i > 0) {
                i -= 1;
                if (self.strides[i] != expected) return false;
                expected *= self.shape[i];
            }
            return true;
        }

        // ── Element-wise ops ──

        pub fn map(self: *const Self, allocator: Allocator, comptime f: fn (T) T) !Self {
            var result = try empty(allocator, self.shape[0..self.ndim]);
            if (self.isContiguous()) {
                for (self.data, 0..) |v, i| result.data[i] = f(v);
            } else {
                for (0..self.size) |i| result.data[i] = f(self.atFlat(i));
            }
            return result;
        }

        pub fn zipWith(self: *const Self, other: *const Self, allocator: Allocator, comptime f: fn (T, T) T) !Self {
            std.debug.assert(self.size == other.size);
            var result = try empty(allocator, self.shape[0..self.ndim]);
            if (self.isContiguous() and other.isContiguous()) {
                for (self.data, other.data, 0..) |a, b, i| result.data[i] = f(a, b);
            } else {
                for (0..self.size) |i| result.data[i] = f(self.atFlat(i), other.atFlat(i));
            }
            return result;
        }

        pub fn add(self: *const Self, other: *const Self, allocator: Allocator) !Self {
            return self.zipWith(other, allocator, struct {
                fn f(a: T, b: T) T { return a + b; }
            }.f);
        }

        pub fn sub(self: *const Self, other: *const Self, allocator: Allocator) !Self {
            return self.zipWith(other, allocator, struct {
                fn f(a: T, b: T) T { return a - b; }
            }.f);
        }

        pub fn mul(self: *const Self, other: *const Self, allocator: Allocator) !Self {
            return self.zipWith(other, allocator, struct {
                fn f(a: T, b: T) T { return a * b; }
            }.f);
        }

        pub fn scalarAdd(self: *const Self, s: T, allocator: Allocator) !Self {
            var result = try empty(allocator, self.shape[0..self.ndim]);
            for (0..self.size) |i| {
                const v = if (self.isContiguous()) self.data[i] else self.atFlat(i);
                result.data[i] = v + s;
            }
            return result;
        }

        pub fn scalarMul(self: *const Self, s: T, allocator: Allocator) !Self {
            var result = try empty(allocator, self.shape[0..self.ndim]);
            for (0..self.size) |i| {
                const v = if (self.isContiguous()) self.data[i] else self.atFlat(i);
                result.data[i] = v * s;
            }
            return result;
        }

        // ── Reductions ──

        pub fn sum(self: *const Self) T {
            var acc: T = std.mem.zeroes(T);
            if (self.isContiguous()) {
                for (self.data) |v| acc += v;
            } else {
                for (0..self.size) |i| acc += self.atFlat(i);
            }
            return acc;
        }

        pub fn max(self: *const Self) T {
            var m: T = if (self.isContiguous()) self.data[0] else self.atFlat(0);
            for (1..self.size) |i| {
                const v = if (self.isContiguous()) self.data[i] else self.atFlat(i);
                if (v > m) m = v;
            }
            return m;
        }

        pub fn min(self: *const Self) T {
            var m: T = if (self.isContiguous()) self.data[0] else self.atFlat(0);
            for (1..self.size) |i| {
                const v = if (self.isContiguous()) self.data[i] else self.atFlat(i);
                if (v < m) m = v;
            }
            return m;
        }

        pub fn mean(self: *const Self) T {
            return self.sum() / toFloat(self.size);
        }

        // ── Matrix multiply (2-D) ──

        pub fn matmul(self: *const Self, other: *const Self, allocator: Allocator) !Self {
            std.debug.assert(self.ndim == 2 and other.ndim == 2);
            const m = self.shape[0];
            const k = self.shape[1];
            std.debug.assert(k == other.shape[0]);
            const n = other.shape[1];
            var result = try zeros(allocator, &[_]i64{ m, n });
            const mu: usize = @intCast(@as(u64, @bitCast(m)));
            const ku: usize = @intCast(@as(u64, @bitCast(k)));
            const nu: usize = @intCast(@as(u64, @bitCast(n)));
            for (0..mu) |i| {
                for (0..ku) |p| {
                    const a_val = self.get(&[_]i64{ @intCast(i), @intCast(p) });
                    for (0..nu) |j| {
                        const b_val = other.get(&[_]i64{ @intCast(p), @intCast(j) });
                        const idx = i * nu + j;
                        result.data[idx] += a_val * b_val;
                    }
                }
            }
            return result;
        }

        // ── Comparison ──

        pub fn equal(self: *const Self, other: *const Self) bool {
            if (self.ndim != other.ndim) return false;
            for (0..self.ndim) |i| {
                if (self.shape[i] != other.shape[i]) return false;
            }
            for (0..self.size) |i| {
                const a = if (self.isContiguous()) self.data[i] else self.atFlat(i);
                const b = if (other.isContiguous()) other.data[i] else other.atFlat(i);
                if (a != b) return false;
            }
            return true;
        }
    };
}

// ── Tests ──

test "tensor basics" {
    const alloc = std.testing.allocator;
    const F32Tensor = Tensor(f32);

    // zeros
    var t = try F32Tensor.zeros(alloc, &[_]i64{ 2, 3 });
    defer t.deinit();
    try std.testing.expectEqual(@as(usize, 6), t.size);
    try std.testing.expectEqual(@as(usize, 2), t.ndim);
    try std.testing.expectEqual(@as(f32, 0.0), t.get(&[_]i64{ 0, 0 }));

    // ones
    var o = try F32Tensor.ones(alloc, &[_]i64{ 2, 2 });
    defer o.deinit();
    try std.testing.expectEqual(@as(f32, 1.0), o.get(&[_]i64{ 1, 1 }));

    // set/get
    t.set(&[_]i64{ 1, 2 }, 42.0);
    try std.testing.expectEqual(@as(f32, 42.0), t.get(&[_]i64{ 1, 2 }));
}

test "tensor reshape and transpose" {
    const alloc = std.testing.allocator;
    const F = Tensor(f32);

    var t = try F.fromSlice(alloc, &[_]f32{ 1, 2, 3, 4, 5, 6 }, &[_]i64{ 2, 3 });
    defer t.deinit();

    // reshape
    const flat = t.reshape(&[_]i64{6});
    try std.testing.expectEqual(@as(usize, 1), flat.ndim);
    try std.testing.expectEqual(@as(f32, 4.0), flat.get(&[_]i64{3}));

    // transpose
    const tr = t.transpose();
    try std.testing.expectEqual(@as(i64, 3), tr.shape[0]);
    try std.testing.expectEqual(@as(i64, 2), tr.shape[1]);
    try std.testing.expectEqual(@as(f32, 2.0), tr.get(&[_]i64{ 0, 1 }));
}

test "tensor arithmetic" {
    const alloc = std.testing.allocator;
    const F = Tensor(f32);

    var a = try F.fromSlice(alloc, &[_]f32{ 1, 2, 3, 4 }, &[_]i64{ 2, 2 });
    defer a.deinit();
    var b = try F.fromSlice(alloc, &[_]f32{ 10, 20, 30, 40 }, &[_]i64{ 2, 2 });
    defer b.deinit();

    var c = try a.add(&b, alloc);
    defer c.deinit();
    try std.testing.expectEqual(@as(f32, 11.0), c.get(&[_]i64{ 0, 0 }));
    try std.testing.expectEqual(@as(f32, 44.0), c.get(&[_]i64{ 1, 1 }));

    try std.testing.expectEqual(@as(f32, 10.0), a.sum());
}

test "tensor matmul" {
    const alloc = std.testing.allocator;
    const F = Tensor(f32);

    var a = try F.fromSlice(alloc, &[_]f32{ 1, 2, 3, 4, 5, 6 }, &[_]i64{ 2, 3 });
    defer a.deinit();
    var b = try F.fromSlice(alloc, &[_]f32{ 7, 8, 9, 10, 11, 12 }, &[_]i64{ 3, 2 });
    defer b.deinit();

    var c = try a.matmul(&b, alloc);
    defer c.deinit();
    try std.testing.expectEqual(@as(f32, 58.0), c.get(&[_]i64{ 0, 0 }));
    try std.testing.expectEqual(@as(f32, 64.0), c.get(&[_]i64{ 0, 1 }));
    try std.testing.expectEqual(@as(f32, 139.0), c.get(&[_]i64{ 1, 0 }));
    try std.testing.expectEqual(@as(f32, 154.0), c.get(&[_]i64{ 1, 1 }));
}
