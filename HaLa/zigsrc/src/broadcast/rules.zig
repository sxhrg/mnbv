// HaLa Tensor Engine - NumPy-style Broadcasting Rules
//
// Broadcasting allows element-wise operations between tensors of different
// shapes by virtually expanding dimensions according to these rules:
//   1. Shapes are compared from trailing (rightmost) dimensions.
//   2. Dimensions are compatible if they are equal, or one of them is 1.
//   3. Missing leading dimensions are treated as 1.

const std = @import("std");
const testing = std.testing;

pub const MAX_NDIM = 32;

pub const BroadcastResult = struct {
    shape: [MAX_NDIM]i64,
    ndim: u32,
    strides_a: [MAX_NDIM]i64,
    strides_b: [MAX_NDIM]i64,
};

pub const BroadcastError = error{IncompatibleShapes};

/// Compute broadcast shape and virtual strides for two tensors.
/// Returns error.IncompatibleShapes if shapes cannot be broadcast together.
pub fn broadcastShapes(
    shape_a: []const i64,
    strides_a: []const i64,
    shape_b: []const i64,
    strides_b: []const i64,
) BroadcastError!BroadcastResult {
    const ndim_a = shape_a.len;
    const ndim_b = shape_b.len;
    const ndim = @max(ndim_a, ndim_b);

    var result: BroadcastResult = .{
        .shape = [_]i64{0} ** MAX_NDIM,
        .ndim = @intCast(ndim),
        .strides_a = [_]i64{0} ** MAX_NDIM,
        .strides_b = [_]i64{0} ** MAX_NDIM,
    };

    var i: usize = 0;
    while (i < ndim) : (i += 1) {
        const idx = ndim - 1 - i;

        const dim_a: i64 = if (i < ndim_a) shape_a[ndim_a - 1 - i] else 1;
        const dim_b: i64 = if (i < ndim_b) shape_b[ndim_b - 1 - i] else 1;

        if (dim_a != dim_b and dim_a != 1 and dim_b != 1) {
            return BroadcastError.IncompatibleShapes;
        }

        result.shape[idx] = @max(dim_a, dim_b);

        // If a dimension is 1 (broadcast), the virtual stride is 0 so the
        // same element is repeated across that axis. Otherwise keep the
        // original stride.
        result.strides_a[idx] = if (dim_a == 1 and dim_b != 1)
            0
        else if (i < ndim_a)
            strides_a[ndim_a - 1 - i]
        else
            0;

        result.strides_b[idx] = if (dim_b == 1 and dim_a != 1)
            0
        else if (i < ndim_b)
            strides_b[ndim_b - 1 - i]
        else
            0;
    }

    return result;
}

/// Check if two shapes are broadcastable without computing strides.
pub fn canBroadcast(shape_a: []const i64, shape_b: []const i64) bool {
    const ndim = @max(shape_a.len, shape_b.len);

    var i: usize = 0;
    while (i < ndim) : (i += 1) {
        const dim_a: i64 = if (i < shape_a.len) shape_a[shape_a.len - 1 - i] else 1;
        const dim_b: i64 = if (i < shape_b.len) shape_b[shape_b.len - 1 - i] else 1;

        if (dim_a != dim_b and dim_a != 1 and dim_b != 1) {
            return false;
        }
    }
    return true;
}

/// Compute the output shape of a broadcast operation.
/// Returns error.IncompatibleShapes if shapes cannot be broadcast.
pub fn broadcastOutputShape(
    shape_a: []const i64,
    shape_b: []const i64,
) BroadcastError![MAX_NDIM]i64 {
    const ndim = @max(shape_a.len, shape_b.len);

    var out: [MAX_NDIM]i64 = [_]i64{0} ** MAX_NDIM;

    var i: usize = 0;
    while (i < ndim) : (i += 1) {
        const idx = ndim - 1 - i;
        const dim_a: i64 = if (i < shape_a.len) shape_a[shape_a.len - 1 - i] else 1;
        const dim_b: i64 = if (i < shape_b.len) shape_b[shape_b.len - 1 - i] else 1;

        if (dim_a != dim_b and dim_a != 1 and dim_b != 1) {
            return BroadcastError.IncompatibleShapes;
        }
        out[idx] = @max(dim_a, dim_b);
    }

    return out;
}

/// Iterator that walks through every element of the broadcast output and
/// yields the corresponding flat byte-offsets into tensors A and B.
pub const BroadcastIterator = struct {
    result: BroadcastResult,
    index: [MAX_NDIM]i64,
    flat_idx: usize,
    total: usize,

    pub fn init(result: BroadcastResult) BroadcastIterator {
        var total: usize = 1;
        var i: u32 = 0;
        while (i < result.ndim) : (i += 1) {
            total *= @intCast(result.shape[i]);
        }

        return .{
            .result = result,
            .index = [_]i64{0} ** MAX_NDIM,
            .flat_idx = 0,
            .total = total,
        };
    }

    pub fn next(self: *BroadcastIterator) ?struct { offset_a: usize, offset_b: usize } {
        if (self.flat_idx >= self.total) return null;

        // Compute offsets from current multi-index.
        var offset_a: i64 = 0;
        var offset_b: i64 = 0;
        var d: u32 = 0;
        while (d < self.result.ndim) : (d += 1) {
            offset_a += self.index[d] * self.result.strides_a[d];
            offset_b += self.index[d] * self.result.strides_b[d];
        }

        // Advance the multi-index (odometer-style, rightmost dimension first).
        var carry: bool = true;
        var k: u32 = self.result.ndim;
        while (k > 0 and carry) {
            k -= 1;
            self.index[k] += 1;
            if (self.index[k] >= self.result.shape[k]) {
                self.index[k] = 0;
            } else {
                carry = false;
            }
        }

        self.flat_idx += 1;

        return .{
            .offset_a = @intCast(offset_a),
            .offset_b = @intCast(offset_b),
        };
    }

    pub fn reset(self: *BroadcastIterator) void {
        self.index = [_]i64{0} ** MAX_NDIM;
        self.flat_idx = 0;
    }
};

/// Determine which axes of `src_shape` must be reduced (summed) to arrive at
/// `dst_shape`. This is the inverse of broadcasting and is used during
/// autograd to accumulate gradients back to the parameter's original shape.
///
/// Returns a boolean mask of length MAX_NDIM where `true` means that axis
/// should be reduced.
pub fn reduceBroadcast(
    src_shape: []const i64,
    dst_shape: []const i64,
) BroadcastError![MAX_NDIM]bool {
    const ndim = src_shape.len;
    const ndim_dst = dst_shape.len;

    // dst must be broadcastable to src.
    if (!canBroadcast(src_shape, dst_shape)) {
        return BroadcastError.IncompatibleShapes;
    }

    var reduce = [_]bool{false} ** MAX_NDIM;

    var i: usize = 0;
    while (i < ndim) : (i += 1) {
        const src_dim = src_shape[ndim - 1 - i];
        const dst_dim: i64 = if (i < ndim_dst) dst_shape[ndim_dst - 1 - i] else 1;

        // Reduce if the destination dimension is 1 but source is larger,
        // or if the destination has fewer dimensions (implicit leading 1s).
        if (dst_dim == 1 and src_dim != 1) {
            reduce[ndim - 1 - i] = true;
        }
    }

    // Leading dimensions that exist in src but not in dst are always reduced.
    if (ndim > ndim_dst) {
        var j: usize = 0;
        while (j < ndim - ndim_dst) : (j += 1) {
            if (src_shape[j] != 1) {
                reduce[j] = true;
            }
        }
    }

    return reduce;
}

// ---------------------------------------------------------------------------
// Helper: build contiguous (row-major) strides from a shape.
// ---------------------------------------------------------------------------
fn contiguousStrides(shape: []const i64) [MAX_NDIM]i64 {
    var strides = [_]i64{0} ** MAX_NDIM;
    if (shape.len == 0) return strides;

    var s: i64 = 1;
    var i: usize = shape.len;
    while (i > 0) {
        i -= 1;
        strides[i] = s;
        s *= shape[i];
    }
    return strides;
}

// ===========================================================================
// Tests
// ===========================================================================

test "same shape - no broadcast needed" {
    const shape = [_]i64{ 3, 4 };
    const strides = contiguousStrides(&shape);

    const result = try broadcastShapes(&shape, &strides, &shape, &strides);
    try testing.expectEqual(@as(u32, 2), result.ndim);
    try testing.expectEqual(@as(i64, 3), result.shape[0]);
    try testing.expectEqual(@as(i64, 4), result.shape[1]);

    // Strides should be unchanged.
    try testing.expectEqual(strides[0], result.strides_a[0]);
    try testing.expectEqual(strides[1], result.strides_a[1]);
    try testing.expectEqual(strides[0], result.strides_b[0]);
    try testing.expectEqual(strides[1], result.strides_b[1]);
}

test "scalar broadcast - [] with [3,4]" {
    const shape_a = [_]i64{};
    const strides_a = contiguousStrides(&shape_a);
    const shape_b = [_]i64{ 3, 4 };
    const strides_b = contiguousStrides(&shape_b);

    const result = try broadcastShapes(&shape_a, &strides_a, &shape_b, &strides_b);
    try testing.expectEqual(@as(u32, 2), result.ndim);
    try testing.expectEqual(@as(i64, 3), result.shape[0]);
    try testing.expectEqual(@as(i64, 4), result.shape[1]);

    // Scalar side should have zero strides (same element everywhere).
    try testing.expectEqual(@as(i64, 0), result.strides_a[0]);
    try testing.expectEqual(@as(i64, 0), result.strides_a[1]);
}

test "row/column broadcast - [1,4] with [3,1]" {
    const shape_a = [_]i64{ 1, 4 };
    const strides_a = contiguousStrides(&shape_a);
    const shape_b = [_]i64{ 3, 1 };
    const strides_b = contiguousStrides(&shape_b);

    const result = try broadcastShapes(&shape_a, &strides_a, &shape_b, &strides_b);
    try testing.expectEqual(@as(u32, 2), result.ndim);
    try testing.expectEqual(@as(i64, 3), result.shape[0]);
    try testing.expectEqual(@as(i64, 4), result.shape[1]);

    // A is broadcast along dim-0, B along dim-1.
    try testing.expectEqual(@as(i64, 0), result.strides_a[0]);
    try testing.expectEqual(@as(i64, 0), result.strides_b[1]);
}

test "higher-dim broadcast - [2,1,4] with [3,1]" {
    const shape_a = [_]i64{ 2, 1, 4 };
    const strides_a = contiguousStrides(&shape_a);
    const shape_b = [_]i64{ 3, 1 };
    const strides_b = contiguousStrides(&shape_b);

    const result = try broadcastShapes(&shape_a, &strides_a, &shape_b, &strides_b);
    try testing.expectEqual(@as(u32, 3), result.ndim);
    try testing.expectEqual(@as(i64, 2), result.shape[0]);
    try testing.expectEqual(@as(i64, 3), result.shape[1]);
    try testing.expectEqual(@as(i64, 4), result.shape[2]);

    // A broadcast along dim-1, B broadcast along dim-0 and dim-2.
    try testing.expectEqual(@as(i64, 0), result.strides_a[1]);
    try testing.expectEqual(@as(i64, 0), result.strides_b[0]);
    try testing.expectEqual(@as(i64, 0), result.strides_b[2]);
}

test "incompatible shapes should error" {
    const shape_a = [_]i64{ 3, 4 };
    const shape_b = [_]i64{ 2, 5 };
    const strides_a = contiguousStrides(&shape_a);
    const strides_b = contiguousStrides(&shape_b);

    const result = broadcastShapes(&shape_a, &strides_a, &shape_b, &strides_b);
    try testing.expectError(BroadcastError.IncompatibleShapes, result);

    try testing.expect(!canBroadcast(&shape_a, &shape_b));
}

test "canBroadcast positive cases" {
    try testing.expect(canBroadcast(&[_]i64{ 1, 4 }, &[_]i64{ 3, 1 }));
    try testing.expect(canBroadcast(&[_]i64{5}, &[_]i64{ 3, 5 }));
    try testing.expect(canBroadcast(&[_]i64{}, &[_]i64{ 2, 3 }));
}

test "broadcastOutputShape" {
    const out = try broadcastOutputShape(&[_]i64{ 1, 4 }, &[_]i64{ 3, 1 });
    try testing.expectEqual(@as(i64, 3), out[0]);
    try testing.expectEqual(@as(i64, 4), out[1]);
}

test "BroadcastIterator walks all elements" {
    const shape_a = [_]i64{ 1, 3 };
    const strides_a = contiguousStrides(&shape_a);
    const shape_b = [_]i64{ 2, 1 };
    const strides_b = contiguousStrides(&shape_b);

    const result = try broadcastShapes(&shape_a, &strides_a, &shape_b, &strides_b);
    var iter = BroadcastIterator.init(result);

    try testing.expectEqual(@as(usize, 6), iter.total);

    var count: usize = 0;
    while (iter.next()) |_| {
        count += 1;
    }
    try testing.expectEqual(@as(usize, 6), count);

    // After reset we can iterate again.
    iter.reset();
    try testing.expectEqual(@as(usize, 0), iter.flat_idx);
    try testing.expect(iter.next() != null);
}

test "reduceBroadcast identifies correct axes" {
    // src [3,4] -> dst [1,4]: reduce axis 0
    const reduce1 = try reduceBroadcast(&[_]i64{ 3, 4 }, &[_]i64{ 1, 4 });
    try testing.expect(reduce1[0]);
    try testing.expect(!reduce1[1]);

    // src [2,3,4] -> dst [4]: reduce axes 0 and 1
    const reduce2 = try reduceBroadcast(&[_]i64{ 2, 3, 4 }, &[_]i64{4});
    try testing.expect(reduce2[0]);
    try testing.expect(reduce2[1]);
    try testing.expect(!reduce2[2]);
}
