//! Image processing module for HaLa in Zig.
//! Self-contained, only std as dependency.

const std = @import("std");
const math = std.math;
const Allocator = std.mem.Allocator;

// ============================================================================
// Image Representation
// ============================================================================

pub const Image = struct {
    data: []f64,
    width: u32,
    height: u32,
    channels: u32,
    allocator: Allocator,

    pub fn init(allocator: Allocator, w: u32, h: u32, ch: u32) !Image {
        const size: usize = @as(usize, w) * @as(usize, h) * @as(usize, ch);
        const d = try allocator.alloc(f64, size);
        @memset(d, 0.0);
        return Image{
            .data = d,
            .width = w,
            .height = h,
            .channels = ch,
            .allocator = allocator,
        };
    }

    pub fn deinit(self: *Image) void {
        self.allocator.free(self.data);
        self.data = &.{};
    }

    pub fn clone(self: *const Image, allocator: Allocator) !Image {
        const size: usize = @as(usize, self.width) * @as(usize, self.height) * @as(usize, self.channels);
        const d = try allocator.alloc(f64, size);
        @memcpy(d, self.data);
        return Image{
            .data = d,
            .width = self.width,
            .height = self.height,
            .channels = self.channels,
            .allocator = allocator,
        };
    }

    pub fn getPixel(self: *const Image, x: u32, y: u32, c: u32) f64 {
        const idx = (@as(usize, y) * @as(usize, self.width) + @as(usize, x)) * @as(usize, self.channels) + @as(usize, c);
        return self.data[idx];
    }

    pub fn setPixel(self: *Image, x: u32, y: u32, c: u32, val: f64) void {
        const idx = (@as(usize, y) * @as(usize, self.width) + @as(usize, x)) * @as(usize, self.channels) + @as(usize, c);
        self.data[idx] = val;
    }

    /// Convert to grayscale using luminance weights (BT.601).
    pub fn toGrayscale(self: *const Image, allocator: Allocator) !Image {
        var gray = try Image.init(allocator, self.width, self.height, 1);
        var y: u32 = 0;
        while (y < self.height) : (y += 1) {
            var x: u32 = 0;
            while (x < self.width) : (x += 1) {
                if (self.channels >= 3) {
                    const r = self.getPixel(x, y, 0);
                    const g = self.getPixel(x, y, 1);
                    const b = self.getPixel(x, y, 2);
                    gray.setPixel(x, y, 0, 0.299 * r + 0.587 * g + 0.114 * b);
                } else {
                    gray.setPixel(x, y, 0, self.getPixel(x, y, 0));
                }
            }
        }
        return gray;
    }
};

// ============================================================================
// Convolution
// ============================================================================

pub const Kernel = struct {
    data: []f64,
    size: u32,

    pub fn get(self: *const Kernel, x: u32, y: u32) f64 {
        return self.data[@as(usize, y) * @as(usize, self.size) + @as(usize, x)];
    }
};

/// Apply 2D convolution to a single-channel image.
pub fn convolve(img: *const Image, kernel: *const Kernel, allocator: Allocator) !Image {
    const half = kernel.size / 2;
    var out = try Image.init(allocator, img.width, img.height, 1);

    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var sum: f64 = 0.0;
            var ky: u32 = 0;
            while (ky < kernel.size) : (ky += 1) {
                var kx: u32 = 0;
                while (kx < kernel.size) : (kx += 1) {
                    const ix = @as(i64, @intCast(x)) + @as(i64, @intCast(kx)) - @as(i64, @intCast(half));
                    const iy = @as(i64, @intCast(y)) + @as(i64, @intCast(ky)) - @as(i64, @intCast(half));
                    if (ix >= 0 and ix < @as(i64, @intCast(img.width)) and iy >= 0 and iy < @as(i64, @intCast(img.height))) {
                        const px = img.getPixel(@intCast(@as(u64, @bitCast(ix))), @intCast(@as(u64, @bitCast(iy))), 0);
                        sum += px * kernel.get(kx, ky);
                    }
                }
            }
            out.setPixel(x, y, 0, sum);
        }
    }
    return out;
}

// ============================================================================
// Gaussian Blur
// ============================================================================

/// Generate a Gaussian kernel of given size and sigma.
pub fn gaussianKernel(allocator: Allocator, size: u32, sigma: f64) !Kernel {
    const data = try allocator.alloc(f64, @as(usize, size) * @as(usize, size));
    const half = @as(f64, @floatFromInt(size / 2));
    var total: f64 = 0.0;

    var y: u32 = 0;
    while (y < size) : (y += 1) {
        var x: u32 = 0;
        while (x < size) : (x += 1) {
            const dx = @as(f64, @floatFromInt(x)) - half;
            const dy = @as(f64, @floatFromInt(y)) - half;
            const val = @exp(-(dx * dx + dy * dy) / (2.0 * sigma * sigma));
            data[@as(usize, y) * @as(usize, size) + @as(usize, x)] = val;
            total += val;
        }
    }

    // Normalize
    for (data) |*v| {
        v.* /= total;
    }

    return Kernel{ .data = data, .size = size };
}

/// Apply Gaussian blur to a single-channel image.
pub fn gaussianBlur(img: *const Image, allocator: Allocator, size: u32, sigma: f64) !Image {
    var kern = try gaussianKernel(allocator, size, sigma);
    defer allocator.free(kern.data);
    return convolve(img, &kern, allocator);
}

// ============================================================================
// Sobel Edge Detection
// ============================================================================

pub fn sobelEdge(img: *const Image, allocator: Allocator) !Image {
    var sobel_x_data = [_]f64{ -1, 0, 1, -2, 0, 2, -1, 0, 1 };
    var sobel_y_data = [_]f64{ -1, -2, -1, 0, 0, 0, 1, 2, 1 };

    var kx = Kernel{ .data = &sobel_x_data, .size = 3 };
    var ky = Kernel{ .data = &sobel_y_data, .size = 3 };

    var gx = try convolve(img, &kx, allocator);
    defer gx.deinit();
    var gy = try convolve(img, &ky, allocator);
    defer gy.deinit();

    var out = try Image.init(allocator, img.width, img.height, 1);
    for (out.data, 0..) |*v, i| {
        v.* = @sqrt(gx.data[i] * gx.data[i] + gy.data[i] * gy.data[i]);
    }
    return out;
}

// ============================================================================
// Threshold
// ============================================================================

pub fn threshold(img: *const Image, allocator: Allocator, thresh: f64) !Image {
    var out = try Image.init(allocator, img.width, img.height, 1);
    for (out.data, 0..) |*v, i| {
        v.* = if (img.data[i] >= thresh) 1.0 else 0.0;
    }
    return out;
}

// ============================================================================
// Histogram
// ============================================================================

pub fn histogram(img: *const Image, bins: u32) ![256]u32 {
    _ = bins;
    var hist = [_]u32{0} ** 256;
    for (img.data) |v| {
        const idx: u8 = @intFromFloat(@min(@max(v * 255.0, 0.0), 255.0));
        hist[idx] += 1;
    }
    return hist;
}

// ============================================================================
// Brightness / Contrast
// ============================================================================

pub fn adjustBrightness(img: *const Image, allocator: Allocator, delta: f64) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    for (out.data, 0..) |*v, i| {
        v.* = @min(@max(img.data[i] + delta, 0.0), 1.0);
    }
    return out;
}

pub fn adjustContrast(img: *const Image, allocator: Allocator, factor: f64) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    for (out.data, 0..) |*v, i| {
        v.* = @min(@max((img.data[i] - 0.5) * factor + 0.5, 0.0), 1.0);
    }
    return out;
}

// ============================================================================
// Invert
// ============================================================================

pub fn invert(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    for (out.data, 0..) |*v, i| {
        v.* = 1.0 - img.data[i];
    }
    return out;
}

// ============================================================================
// Flip Horizontal / Vertical
// ============================================================================

pub fn flipHorizontal(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var c: u32 = 0;
            while (c < img.channels) : (c += 1) {
                out.setPixel(img.width - 1 - x, y, c, img.getPixel(x, y, c));
            }
        }
    }
    return out;
}

pub fn flipVertical(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var c: u32 = 0;
            while (c < img.channels) : (c += 1) {
                out.setPixel(x, img.height - 1 - y, c, img.getPixel(x, y, c));
            }
        }
    }
    return out;
}

// ============================================================================
// Crop
// ============================================================================

pub fn crop(img: *const Image, allocator: Allocator, x0: u32, y0: u32, w: u32, h: u32) !Image {
    var out = try Image.init(allocator, w, h, img.channels);
    var y: u32 = 0;
    while (y < h) : (y += 1) {
        var x: u32 = 0;
        while (x < w) : (x += 1) {
            var c: u32 = 0;
            while (c < img.channels) : (c += 1) {
                out.setPixel(x, y, c, img.getPixel(x0 + x, y0 + y, c));
            }
        }
    }
    return out;
}

// ============================================================================
// Resize (Nearest Neighbor)
// ============================================================================

pub fn resize(img: *const Image, allocator: Allocator, new_w: u32, new_h: u32) !Image {
    var out = try Image.init(allocator, new_w, new_h, img.channels);
    var y: u32 = 0;
    while (y < new_h) : (y += 1) {
        var x: u32 = 0;
        while (x < new_w) : (x += 1) {
            const src_x: u32 = @intFromFloat(@as(f64, @floatFromInt(x)) * @as(f64, @floatFromInt(img.width)) / @as(f64, @floatFromInt(new_w)));
            const src_y: u32 = @intFromFloat(@as(f64, @floatFromInt(y)) * @as(f64, @floatFromInt(img.height)) / @as(f64, @floatFromInt(new_h)));
            var c: u32 = 0;
            while (c < img.channels) : (c += 1) {
                out.setPixel(x, y, c, img.getPixel(src_x, src_y, c));
            }
        }
    }
    return out;
}

// ============================================================================
// Rotate 90 degrees clockwise
// ============================================================================

pub fn rotate90(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.height, img.width, img.channels);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var c: u32 = 0;
            while (c < img.channels) : (c += 1) {
                out.setPixel(img.height - 1 - y, x, c, img.getPixel(x, y, c));
            }
        }
    }
    return out;
}

// ============================================================================
// Blend two images (alpha blend)
// ============================================================================

pub fn blend(a: *const Image, b: *const Image, allocator: Allocator, alpha: f64) !Image {
    var out = try Image.init(allocator, a.width, a.height, a.channels);
    for (out.data, 0..) |*v, i| {
        v.* = a.data[i] * (1.0 - alpha) + b.data[i] * alpha;
    }
    return out;
}

// ============================================================================
// Gamma Correction
// ============================================================================

pub fn gammaCorrection(img: *const Image, allocator: Allocator, gamma: f64) !Image {
    var out = try Image.init(allocator, img.width, img.height, img.channels);
    for (out.data, 0..) |*v, i| {
        v.* = math.pow(f64, @max(img.data[i], 0.0), 1.0 / gamma);
    }
    return out;
}

// ============================================================================
// Box Blur
// ============================================================================

pub fn boxBlur(img: *const Image, allocator: Allocator, size: u32) !Image {
    const n = @as(f64, @floatFromInt(size * size));
    const data = try allocator.alloc(f64, @as(usize, size) * @as(usize, size));
    defer allocator.free(data);
    for (data) |*v| {
        v.* = 1.0 / n;
    }
    var kern = Kernel{ .data = data, .size = size };
    return convolve(img, &kern, allocator);
}

// ============================================================================
// Sharpen
// ============================================================================

pub fn sharpen(img: *const Image, allocator: Allocator) !Image {
    var kern_data = [_]f64{ 0, -1, 0, -1, 5, -1, 0, -1, 0 };
    var kern = Kernel{ .data = &kern_data, .size = 3 };
    return convolve(img, &kern, allocator);
}

// ============================================================================
// Median Filter (3x3)
// ============================================================================

pub fn medianFilter(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, 1);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var buf: [9]f64 = undefined;
            var count: usize = 0;
            var dy: i64 = -1;
            while (dy <= 1) : (dy += 1) {
                var dx: i64 = -1;
                while (dx <= 1) : (dx += 1) {
                    const nx = @as(i64, @intCast(x)) + dx;
                    const ny = @as(i64, @intCast(y)) + dy;
                    if (nx >= 0 and nx < @as(i64, @intCast(img.width)) and ny >= 0 and ny < @as(i64, @intCast(img.height))) {
                        buf[count] = img.getPixel(@intCast(@as(u64, @bitCast(nx))), @intCast(@as(u64, @bitCast(ny))), 0);
                        count += 1;
                    }
                }
            }
            var slice = buf[0..count];
            std.mem.sort(f64, slice, {}, std.sort.asc(f64));
            out.setPixel(x, y, 0, slice[count / 2]);
        }
    }
    return out;
}

// ============================================================================
// Histogram Equalization
// ============================================================================

pub fn histogramEqualize(img: *const Image, allocator: Allocator) !Image {
    var hist = [_]u32{0} ** 256;
    for (img.data) |v| {
        const idx: u8 = @intFromFloat(@min(@max(v * 255.0, 0.0), 255.0));
        hist[idx] += 1;
    }
    var cdf: [256]f64 = undefined;
    var cumulative: u32 = 0;
    const total = @as(f64, @floatFromInt(img.width)) * @as(f64, @floatFromInt(img.height));
    for (hist, 0..) |h, i| {
        cumulative += h;
        cdf[i] = @as(f64, @floatFromInt(cumulative)) / total;
    }
    var out = try Image.init(allocator, img.width, img.height, 1);
    for (out.data, 0..) |*v, i| {
        const idx: u8 = @intFromFloat(@min(@max(img.data[i] * 255.0, 0.0), 255.0));
        v.* = cdf[idx];
    }
    return out;
}

// ============================================================================
// Dilation (binary, 3x3 structuring element)
// ============================================================================

pub fn dilate(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, 1);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var max_val: f64 = 0.0;
            var dy: i64 = -1;
            while (dy <= 1) : (dy += 1) {
                var dx: i64 = -1;
                while (dx <= 1) : (dx += 1) {
                    const nx = @as(i64, @intCast(x)) + dx;
                    const ny = @as(i64, @intCast(y)) + dy;
                    if (nx >= 0 and nx < @as(i64, @intCast(img.width)) and ny >= 0 and ny < @as(i64, @intCast(img.height))) {
                        const val = img.getPixel(@intCast(@as(u64, @bitCast(nx))), @intCast(@as(u64, @bitCast(ny))), 0);
                        if (val > max_val) max_val = val;
                    }
                }
            }
            out.setPixel(x, y, 0, max_val);
        }
    }
    return out;
}

// ============================================================================
// Erosion (binary, 3x3 structuring element)
// ============================================================================

pub fn erode(img: *const Image, allocator: Allocator) !Image {
    var out = try Image.init(allocator, img.width, img.height, 1);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            var min_val: f64 = 1.0;
            var dy: i64 = -1;
            while (dy <= 1) : (dy += 1) {
                var dx: i64 = -1;
                while (dx <= 1) : (dx += 1) {
                    const nx = @as(i64, @intCast(x)) + dx;
                    const ny = @as(i64, @intCast(y)) + dy;
                    if (nx >= 0 and nx < @as(i64, @intCast(img.width)) and ny >= 0 and ny < @as(i64, @intCast(img.height))) {
                        const val = img.getPixel(@intCast(@as(u64, @bitCast(nx))), @intCast(@as(u64, @bitCast(ny))), 0);
                        if (val < min_val) min_val = val;
                    }
                }
            }
            out.setPixel(x, y, 0, min_val);
        }
    }
    return out;
}

// ============================================================================
// Channel Extract
// ============================================================================

pub fn extractChannel(img: *const Image, allocator: Allocator, channel: u32) !Image {
    var out = try Image.init(allocator, img.width, img.height, 1);
    var y: u32 = 0;
    while (y < img.height) : (y += 1) {
        var x: u32 = 0;
        while (x < img.width) : (x += 1) {
            out.setPixel(x, y, 0, img.getPixel(x, y, channel));
        }
    }
    return out;
}

// ============================================================================
// Tests
// ============================================================================

test "brightness adjusts pixel values" {
    const allocator = std.testing.allocator;
    var img = try Image.init(allocator, 2, 2, 1);
    defer img.deinit();
    img.data[0] = 0.5;
    img.data[1] = 0.3;
    img.data[2] = 0.8;
    img.data[3] = 0.1;
    var bright = try adjustBrightness(&img, allocator, 0.1);
    defer bright.deinit();
    try std.testing.expectApproxEqAbs(@as(f64, 0.6), bright.data[0], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.4), bright.data[1], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.9), bright.data[2], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.2), bright.data[3], 1e-9);
}

test "invert produces complement" {
    const allocator = std.testing.allocator;
    var img = try Image.init(allocator, 2, 1, 1);
    defer img.deinit();
    img.data[0] = 0.0;
    img.data[1] = 1.0;
    var inv = try invert(&img, allocator);
    defer inv.deinit();
    try std.testing.expectApproxEqAbs(@as(f64, 1.0), inv.data[0], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.0), inv.data[1], 1e-9);
}

test "flip horizontal mirrors pixels" {
    const allocator = std.testing.allocator;
    var img = try Image.init(allocator, 3, 1, 1);
    defer img.deinit();
    img.data[0] = 0.1;
    img.data[1] = 0.2;
    img.data[2] = 0.3;
    var flipped = try flipHorizontal(&img, allocator);
    defer flipped.deinit();
    try std.testing.expectApproxEqAbs(@as(f64, 0.3), flipped.data[0], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.2), flipped.data[1], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.1), flipped.data[2], 1e-9);
}

test "crop extracts subregion" {
    const allocator = std.testing.allocator;
    var img = try Image.init(allocator, 4, 4, 1);
    defer img.deinit();
    img.setPixel(1, 1, 0, 0.5);
    img.setPixel(2, 1, 0, 0.6);
    img.setPixel(1, 2, 0, 0.7);
    img.setPixel(2, 2, 0, 0.8);
    var cropped = try crop(&img, allocator, 1, 1, 2, 2);
    defer cropped.deinit();
    try std.testing.expectEqual(@as(u32, 2), cropped.width);
    try std.testing.expectEqual(@as(u32, 2), cropped.height);
    try std.testing.expectApproxEqAbs(@as(f64, 0.5), cropped.getPixel(0, 0, 0), 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 0.8), cropped.getPixel(1, 1, 0), 1e-9);
}

test "rotate90 swaps dimensions" {
    const allocator = std.testing.allocator;
    var img = try Image.init(allocator, 3, 2, 1);
    defer img.deinit();
    var rotated = try rotate90(&img, allocator);
    defer rotated.deinit();
    try std.testing.expectEqual(@as(u32, 2), rotated.width);
    try std.testing.expectEqual(@as(u32, 3), rotated.height);
}
