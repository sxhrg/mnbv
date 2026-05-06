//! HaLa Data Type System — comptime dtype specialization.
//!
//! Provides zero-cost generic numeric types via Zig's comptime.
//! Each dtype generates specialized code paths at compile time.

const std = @import("std");
const math = std.math;

/// Supported data types (matches C hala_dtype_t).
pub const DType = enum(u8) {
    f32 = 0,
    f64 = 1,
    i32 = 2,
    i64 = 3,
    u8 = 4,
    bool_ = 5,
    c64 = 6, // complex64 (2x f32)
    c128 = 7, // complex128 (2x f64)

    /// Get the Zig native type for this dtype.
    pub fn Native(comptime self: DType) type {
        return switch (self) {
            .f32 => f32,
            .f64 => f64,
            .i32 => i32,
            .i64 => i64,
            .u8 => u8,
            .bool_ => bool,
            .c64 => Complex(f32),
            .c128 => Complex(f64),
        };
    }

    /// Size in bytes.
    pub fn sizeOf(self: DType) usize {
        return switch (self) {
            .f32 => 4,
            .f64 => 8,
            .i32 => 4,
            .i64 => 8,
            .u8 => 1,
            .bool_ => 1,
            .c64 => 8,
            .c128 => 16,
        };
    }

    /// Whether this is a floating-point type.
    pub fn isFloat(self: DType) bool {
        return switch (self) {
            .f32, .f64 => true,
            else => false,
        };
    }

    /// Whether this is a complex type.
    pub fn isComplex(self: DType) bool {
        return switch (self) {
            .c64, .c128 => true,
            else => false,
        };
    }

    /// Whether this is an integer type.
    pub fn isInt(self: DType) bool {
        return switch (self) {
            .i32, .i64, .u8 => true,
            else => false,
        };
    }

    /// Get the real component dtype for complex types.
    pub fn realDtype(self: DType) DType {
        return switch (self) {
            .c64 => .f32,
            .c128 => .f64,
            else => self,
        };
    }

    /// Promote two dtypes to a common type (for binary ops).
    pub fn promote(a: DType, b: DType) DType {
        if (a == b) return a;
        // Complex wins
        if (a.isComplex() or b.isComplex()) {
            if (a == .c128 or b == .c128 or a == .f64 or b == .f64) return .c128;
            return .c64;
        }
        // Float wins over int
        if (a.isFloat() or b.isFloat()) {
            if (a == .f64 or b == .f64) return .f64;
            return .f32;
        }
        // Int promotion
        if (a == .i64 or b == .i64) return .i64;
        if (a == .i32 or b == .i32) return .i32;
        return .u8;
    }

    pub fn name(self: DType) []const u8 {
        return switch (self) {
            .f32 => "float32",
            .f64 => "float64",
            .i32 => "int32",
            .i64 => "int64",
            .u8 => "uint8",
            .bool_ => "bool",
            .c64 => "complex64",
            .c128 => "complex128",
        };
    }
};

/// Complex number type.
pub fn Complex(comptime T: type) type {
    return struct {
        re: T,
        im: T,

        const Self = @This();

        pub fn init(re: T, im: T) Self {
            return .{ .re = re, .im = im };
        }

        pub fn zero() Self {
            return .{ .re = 0, .im = 0 };
        }

        pub fn one() Self {
            return .{ .re = 1, .im = 0 };
        }

        pub fn add(a: Self, b: Self) Self {
            return .{ .re = a.re + b.re, .im = a.im + b.im };
        }

        pub fn sub(a: Self, b: Self) Self {
            return .{ .re = a.re - b.re, .im = a.im - b.im };
        }

        pub fn mul(a: Self, b: Self) Self {
            return .{
                .re = a.re * b.re - a.im * b.im,
                .im = a.re * b.im + a.im * b.re,
            };
        }

        pub fn div(a: Self, b: Self) Self {
            const denom = b.re * b.re + b.im * b.im;
            return .{
                .re = (a.re * b.re + a.im * b.im) / denom,
                .im = (a.im * b.re - a.re * b.im) / denom,
            };
        }

        pub fn conj(self: Self) Self {
            return .{ .re = self.re, .im = -self.im };
        }

        pub fn abs(self: Self) T {
            return @sqrt(self.re * self.re + self.im * self.im);
        }

        pub fn arg(self: Self) T {
            return math.atan2(self.im, self.re);
        }

        pub fn scale(self: Self, s: T) Self {
            return .{ .re = self.re * s, .im = self.im * s };
        }

        pub fn neg(self: Self) Self {
            return .{ .re = -self.re, .im = -self.im };
        }

        pub fn exp_(self: Self) Self {
            const e = @exp(self.re);
            return .{ .re = e * @cos(self.im), .im = e * @sin(self.im) };
        }
    };
}

/// Cast a scalar value from one type to another.
pub fn castScalar(comptime From: type, comptime To: type, val: From) To {
    if (From == To) return val;

    // Bool conversions
    if (From == bool) {
        if (To == f32 or To == f64) return if (val) 1.0 else 0.0;
        return if (val) @as(To, 1) else @as(To, 0);
    }
    if (To == bool) {
        return val != 0;
    }

    // Float <-> Float
    if ((@typeInfo(From) == .float) and (@typeInfo(To) == .float)) {
        return @floatCast(val);
    }

    // Int <-> Int
    if ((@typeInfo(From) == .int) and (@typeInfo(To) == .int)) {
        return @intCast(val);
    }

    // Int -> Float
    if ((@typeInfo(From) == .int) and (@typeInfo(To) == .float)) {
        return @floatFromInt(val);
    }

    // Float -> Int
    if ((@typeInfo(From) == .float) and (@typeInfo(To) == .int)) {
        return @intFromFloat(val);
    }

    @compileError("Unsupported cast: " ++ @typeName(From) ++ " -> " ++ @typeName(To));
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "dtype_sizes" {
    try std.testing.expectEqual(@as(usize, 4), DType.f32.sizeOf());
    try std.testing.expectEqual(@as(usize, 8), DType.f64.sizeOf());
    try std.testing.expectEqual(@as(usize, 16), DType.c128.sizeOf());
}

test "dtype_promotion" {
    try std.testing.expectEqual(DType.f64, DType.promote(.f32, .f64));
    try std.testing.expectEqual(DType.f32, DType.promote(.i32, .f32));
    try std.testing.expectEqual(DType.c128, DType.promote(.c64, .f64));
    try std.testing.expectEqual(DType.i64, DType.promote(.i32, .i64));
}

test "complex_arithmetic" {
    const C = Complex(f64);
    const a = C.init(3, 4);
    const b = C.init(1, -2);
    const sum = C.add(a, b);
    try std.testing.expectApproxEqAbs(@as(f64, 4.0), sum.re, 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, 2.0), sum.im, 1e-12);

    const prod = C.mul(a, b);
    try std.testing.expectApproxEqAbs(@as(f64, 11.0), prod.re, 1e-12);
    try std.testing.expectApproxEqAbs(@as(f64, -2.0), prod.im, 1e-12);

    try std.testing.expectApproxEqAbs(@as(f64, 5.0), a.abs(), 1e-12);
}
