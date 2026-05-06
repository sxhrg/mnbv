//! HaLa SIMD Dispatch — Comptime-specialized SIMD operations via @Vector.
//!
//! Uses Zig's @Vector for portable SIMD. At comptime, selects the optimal
//! vector width based on target CPU features. Falls back to scalar loops
//! when SIMD is unavailable.

const std = @import("std");
const math = std.math;

/// Preferred vector width for f64 operations.
pub const VEC_F64_WIDTH = blk: {
    const features = @import("builtin").cpu.features;
    if (std.Target.x86.featureSetHas(features, .avx512f)) break :blk 8;
    if (std.Target.x86.featureSetHas(features, .avx2) or
        std.Target.x86.featureSetHas(features, .avx)) break :blk 4;
    if (std.Target.x86.featureSetHas(features, .sse2)) break :blk 2;
    break :blk 1; // scalar fallback
};

/// Preferred vector width for f32 operations.
pub const VEC_F32_WIDTH = VEC_F64_WIDTH * 2;

/// Vectorized add: c[i] = a[i] + b[i]
pub fn vadd(comptime T: type, a: []const T, b: []const T, c: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        c[i..][0..W].* = va + vb;
    }
    // Scalar tail
    while (i < n) : (i += 1) {
        c[i] = a[i] + b[i];
    }
}

/// Vectorized subtract: c[i] = a[i] - b[i]
pub fn vsub(comptime T: type, a: []const T, b: []const T, c: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        c[i..][0..W].* = va - vb;
    }
    while (i < n) : (i += 1) {
        c[i] = a[i] - b[i];
    }
}

/// Vectorized multiply: c[i] = a[i] * b[i]
pub fn vmul(comptime T: type, a: []const T, b: []const T, c: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        c[i..][0..W].* = va * vb;
    }
    while (i < n) : (i += 1) {
        c[i] = a[i] * b[i];
    }
}

/// Vectorized divide: c[i] = a[i] / b[i]
pub fn vdiv(comptime T: type, a: []const T, b: []const T, c: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        c[i..][0..W].* = va / vb;
    }
    while (i < n) : (i += 1) {
        c[i] = a[i] / b[i];
    }
}

/// Vectorized FMA: d[i] = a[i] * b[i] + c[i]
pub fn vfma(comptime T: type, a: []const T, b: []const T, c: []const T, d: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        const vc: @Vector(W, T) = c[i..][0..W].*;
        d[i..][0..W].* = @mulAdd(@Vector(W, T), va, vb, vc);
    }
    while (i < n) : (i += 1) {
        d[i] = @mulAdd(T, a[i], b[i], c[i]);
    }
}

/// Vectorized scale: b[i] = a[i] * s
pub fn vscale(comptime T: type, a: []const T, s: T, b: []T) void {
    const n = a.len;
    const W = vecWidth(T);
    const vs: @Vector(W, T) = @splat(s);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        b[i..][0..W].* = va * vs;
    }
    while (i < n) : (i += 1) {
        b[i] = a[i] * s;
    }
}

/// Vectorized dot product: sum(a[i] * b[i])
pub fn vdot(comptime T: type, a: []const T, b: []const T) T {
    const n = a.len;
    const W = vecWidth(T);
    var acc: @Vector(W, T) = @splat(@as(T, 0));

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        const vb: @Vector(W, T) = b[i..][0..W].*;
        acc = @mulAdd(@Vector(W, T), va, vb, acc);
    }
    var sum = @reduce(.Add, acc);
    while (i < n) : (i += 1) {
        sum += a[i] * b[i];
    }
    return sum;
}

/// Vectorized sum: sum(a[i])
pub fn vsum(comptime T: type, a: []const T) T {
    const n = a.len;
    const W = vecWidth(T);
    var acc: @Vector(W, T) = @splat(@as(T, 0));

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        acc += va;
    }
    var sum = @reduce(.Add, acc);
    while (i < n) : (i += 1) {
        sum += a[i];
    }
    return sum;
}

/// Vectorized max
pub fn vmax(comptime T: type, a: []const T) T {
    if (a.len == 0) return 0;
    const n = a.len;
    const W = vecWidth(T);
    var acc: @Vector(W, T) = @splat(a[0]);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        acc = @max(acc, va);
    }
    var m = @reduce(.Max, acc);
    while (i < n) : (i += 1) {
        if (a[i] > m) m = a[i];
    }
    return m;
}

/// Vectorized min
pub fn vmin(comptime T: type, a: []const T) T {
    if (a.len == 0) return 0;
    const n = a.len;
    const W = vecWidth(T);
    var acc: @Vector(W, T) = @splat(a[0]);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        acc = @min(acc, va);
    }
    var m = @reduce(.Min, acc);
    while (i < n) : (i += 1) {
        if (a[i] < m) m = a[i];
    }
    return m;
}

/// Vectorized abs: b[i] = |a[i]|
pub fn vabs(comptime T: type, a: []const T, b: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        b[i..][0..W].* = @abs(va);
    }
    while (i < n) : (i += 1) {
        b[i] = @abs(a[i]);
    }
}

/// Vectorized sqrt: b[i] = sqrt(a[i])
pub fn vsqrt(comptime T: type, a: []const T, b: []T) void {
    const n = a.len;
    const W = vecWidth(T);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const va: @Vector(W, T) = a[i..][0..W].*;
        b[i..][0..W].* = @sqrt(va);
    }
    while (i < n) : (i += 1) {
        b[i] = @sqrt(a[i]);
    }
}

/// Vectorized L2 norm: sqrt(sum(a[i]^2))
pub fn vnorm(comptime T: type, a: []const T) T {
    return @sqrt(vdot(T, a, a));
}

/// Vectorized axpy: y[i] = a * x[i] + y[i]  (BLAS Level 1)
pub fn vaxpy(comptime T: type, alpha: T, x: []const T, y: []T) void {
    const n = x.len;
    const W = vecWidth(T);
    const va: @Vector(W, T) = @splat(alpha);

    var i: usize = 0;
    while (i + W <= n) : (i += W) {
        const vx: @Vector(W, T) = x[i..][0..W].*;
        var vy: @Vector(W, T) = y[i..][0..W].*;
        vy = @mulAdd(@Vector(W, T), va, vx, vy);
        y[i..][0..W].* = vy;
    }
    while (i < n) : (i += 1) {
        y[i] = @mulAdd(T, alpha, x[i], y[i]);
    }
}

/// Get optimal vector width for a given type.
fn vecWidth(comptime T: type) comptime_int {
    return switch (T) {
        f64 => VEC_F64_WIDTH,
        f32 => VEC_F32_WIDTH,
        else => 1,
    };
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "simd_vadd" {
    var a = [_]f64{ 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    var b = [_]f64{ 9, 8, 7, 6, 5, 4, 3, 2, 1 };
    var c: [9]f64 = undefined;
    vadd(f64, &a, &b, &c);
    for (c) |v| {
        try std.testing.expectApproxEqAbs(@as(f64, 10.0), v, 1e-12);
    }
}

test "simd_vdot" {
    var a = [_]f64{ 1, 2, 3, 4, 5 };
    var b = [_]f64{ 5, 4, 3, 2, 1 };
    const d = vdot(f64, &a, &b);
    try std.testing.expectApproxEqAbs(@as(f64, 35.0), d, 1e-12);
}

test "simd_vnorm" {
    var a = [_]f64{ 3, 4 };
    try std.testing.expectApproxEqAbs(@as(f64, 5.0), vnorm(f64, &a), 1e-12);
}

test "simd_vaxpy" {
    var x = [_]f64{ 1, 2, 3 };
    var y = [_]f64{ 10, 20, 30 };
    vaxpy(f64, 2.0, &x, &y);
    try std.testing.expectApproxEqAbs(@as(f64, 12.0), y[0], 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 24.0), y[1], 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 36.0), y[2], 1e-12);
}
