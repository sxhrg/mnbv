const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Canny Edge Detection
// ═══════════════════════════════════════════════════════════════════

pub fn gaussianBlur5x5(input: []const f64, output: []f64, w: usize, h: usize) void {
    const kernel = [5][5]f64{
        .{ 1, 4, 7, 4, 1 },
        .{ 4, 16, 26, 16, 4 },
        .{ 7, 26, 41, 26, 7 },
        .{ 4, 16, 26, 16, 4 },
        .{ 1, 4, 7, 4, 1 },
    };
    const norm = 1.0 / 273.0;

    for (0..h) |y| {
        for (0..w) |x| {
            var sum: f64 = 0;
            for (0..5) |ky| {
                for (0..5) |kx| {
                    const iy_s: i64 = @as(i64, @intCast(y)) + @as(i64, @intCast(ky)) - 2;
                    const ix_s: i64 = @as(i64, @intCast(x)) + @as(i64, @intCast(kx)) - 2;
                    if (iy_s >= 0 and iy_s < @as(i64, @intCast(h)) and ix_s >= 0 and ix_s < @as(i64, @intCast(w))) {
                        const iy: usize = @intCast(iy_s);
                        const ix: usize = @intCast(ix_s);
                        sum += input[iy * w + ix] * kernel[ky][kx];
                    }
                }
            }
            output[y * w + x] = sum * norm;
        }
    }
}

pub fn sobelGradient(input: []const f64, gx: []f64, gy: []f64, mag: []f64, dir: []f64, w: usize, h: usize) void {
    const sx = [3][3]f64{ .{ -1, 0, 1 }, .{ -2, 0, 2 }, .{ -1, 0, 1 } };
    const sy = [3][3]f64{ .{ -1, -2, -1 }, .{ 0, 0, 0 }, .{ 1, 2, 1 } };

    for (1..h - 1) |y| {
        for (1..w - 1) |x| {
            var sum_x: f64 = 0;
            var sum_y: f64 = 0;
            for (0..3) |ky| {
                for (0..3) |kx| {
                    const val = input[(y + ky - 1) * w + (x + kx - 1)];
                    sum_x += val * sx[ky][kx];
                    sum_y += val * sy[ky][kx];
                }
            }
            const idx = y * w + x;
            gx[idx] = sum_x;
            gy[idx] = sum_y;
            mag[idx] = @sqrt(sum_x * sum_x + sum_y * sum_y);
            dir[idx] = math.atan2(sum_y, sum_x);
        }
    }
}

pub fn nonMaxSuppression(mag: []const f64, dir: []const f64, output: []f64, w: usize, h: usize) void {
    for (1..h - 1) |y| {
        for (1..w - 1) |x| {
            const idx = y * w + x;
            var angle = dir[idx] * 180.0 / math.pi;
            if (angle < 0) angle += 180.0;

            var q: f64 = 0;
            var r: f64 = 0;

            if (angle < 22.5 or angle >= 157.5) {
                q = mag[y * w + x + 1];
                r = mag[y * w + x - 1];
            } else if (angle < 67.5) {
                q = mag[(y + 1) * w + x - 1];
                r = mag[(y - 1) * w + x + 1];
            } else if (angle < 112.5) {
                q = mag[(y + 1) * w + x];
                r = mag[(y - 1) * w + x];
            } else {
                q = mag[(y - 1) * w + x - 1];
                r = mag[(y + 1) * w + x + 1];
            }

            output[idx] = if (mag[idx] >= q and mag[idx] >= r) mag[idx] else 0;
        }
    }
}

pub fn doubleThreshold(input: []const f64, output: []f64, n: usize, low: f64, high: f64) void {
    for (0..n) |i| {
        if (input[i] >= high) {
            output[i] = 255.0; // strong
        } else if (input[i] >= low) {
            output[i] = 128.0; // weak
        } else {
            output[i] = 0.0;
        }
    }
}

pub fn hysteresis(input: []f64, w: usize, h: usize) void {
    var changed = true;
    while (changed) {
        changed = false;
        for (1..h - 1) |y| {
            for (1..w - 1) |x| {
                const idx = y * w + x;
                if (input[idx] == 128.0) {
                    // Check 8-neighbors for strong edge
                    var has_strong = false;
                    for ([_]i64{ -1, 0, 1 }) |dy| {
                        for ([_]i64{ -1, 0, 1 }) |dx| {
                            if (dy == 0 and dx == 0) continue;
                            const ny: usize = @intCast(@as(i64, @intCast(y)) + dy);
                            const nx: usize = @intCast(@as(i64, @intCast(x)) + dx);
                            if (input[ny * w + nx] == 255.0) has_strong = true;
                        }
                    }
                    if (has_strong) {
                        input[idx] = 255.0;
                        changed = true;
                    }
                }
            }
        }
    }
    // Suppress remaining weak edges
    for (0..w * h) |i| {
        if (input[i] != 255.0) input[i] = 0;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Harris Corner Detection
// ═══════════════════════════════════════════════════════════════════

pub fn harrisResponse(input: []const f64, response: []f64, w: usize, h: usize, k: f64) void {
    for (1..h - 1) |y| {
        for (1..w - 1) |x| {
            var ixx: f64 = 0;
            var iyy: f64 = 0;
            var ixy: f64 = 0;

            // Compute gradients in 3x3 window
            for ([_]i64{ -1, 0, 1 }) |dy| {
                for ([_]i64{ -1, 0, 1 }) |dx| {
                    const cy: usize = @intCast(@as(i64, @intCast(y)) + dy);
                    const cx: usize = @intCast(@as(i64, @intCast(x)) + dx);

                    // Gradient using central differences
                    const gx = if (cx + 1 < w and cx >= 1) (input[cy * w + cx + 1] - input[cy * w + cx - 1]) / 2.0 else 0;
                    const gy = if (cy + 1 < h and cy >= 1) (input[(cy + 1) * w + cx] - input[(cy - 1) * w + cx]) / 2.0 else 0;

                    ixx += gx * gx;
                    iyy += gy * gy;
                    ixy += gx * gy;
                }
            }

            const det = ixx * iyy - ixy * ixy;
            const trace = ixx + iyy;
            response[y * w + x] = det - k * trace * trace;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Morphological Operations
// ═══════════════════════════════════════════════════════════════════

pub fn dilate(input: []const f64, output: []f64, w: usize, h: usize) void {
    for (0..h) |y| {
        for (0..w) |x| {
            var max_val: f64 = -math.inf(f64);
            for ([_]i64{ -1, 0, 1 }) |dy| {
                for ([_]i64{ -1, 0, 1 }) |dx| {
                    const ny_s = @as(i64, @intCast(y)) + dy;
                    const nx_s = @as(i64, @intCast(x)) + dx;
                    if (ny_s >= 0 and ny_s < @as(i64, @intCast(h)) and nx_s >= 0 and nx_s < @as(i64, @intCast(w))) {
                        const ny: usize = @intCast(ny_s);
                        const nx: usize = @intCast(nx_s);
                        if (input[ny * w + nx] > max_val) max_val = input[ny * w + nx];
                    }
                }
            }
            output[y * w + x] = max_val;
        }
    }
}

pub fn erode(input: []const f64, output: []f64, w: usize, h: usize) void {
    for (0..h) |y| {
        for (0..w) |x| {
            var min_val: f64 = math.inf(f64);
            for ([_]i64{ -1, 0, 1 }) |dy| {
                for ([_]i64{ -1, 0, 1 }) |dx| {
                    const ny_s = @as(i64, @intCast(y)) + dy;
                    const nx_s = @as(i64, @intCast(x)) + dx;
                    if (ny_s >= 0 and ny_s < @as(i64, @intCast(h)) and nx_s >= 0 and nx_s < @as(i64, @intCast(w))) {
                        const ny: usize = @intCast(ny_s);
                        const nx: usize = @intCast(nx_s);
                        if (input[ny * w + nx] < min_val) min_val = input[ny * w + nx];
                    }
                }
            }
            output[y * w + x] = min_val;
        }
    }
}

pub fn morphOpen(input: []const f64, output: []f64, temp: []f64, w: usize, h: usize) void {
    erode(input, temp, w, h);
    dilate(temp, output, w, h);
}

pub fn morphClose(input: []const f64, output: []f64, temp: []f64, w: usize, h: usize) void {
    dilate(input, temp, w, h);
    erode(temp, output, w, h);
}

// ═══════════════════════════════════════════════════════════════════
// Hough Transform (Line Detection)
// ═══════════════════════════════════════════════════════════════════

pub fn houghAccumulator(
    edges: []const f64,
    accumulator: []f64,
    w: usize,
    h: usize,
    num_rho: usize,
    num_theta: usize,
    threshold: f64,
) void {
    const max_rho = @sqrt(@as(f64, @floatFromInt(w * w + h * h)));
    const rho_step = 2.0 * max_rho / @as(f64, @floatFromInt(num_rho));
    const theta_step = math.pi / @as(f64, @floatFromInt(num_theta));

    // Clear accumulator
    for (0..num_rho * num_theta) |i| accumulator[i] = 0;

    for (0..h) |y| {
        for (0..w) |x| {
            if (edges[y * w + x] < threshold) continue;
            for (0..num_theta) |t| {
                const theta = @as(f64, @floatFromInt(t)) * theta_step;
                const rho = @as(f64, @floatFromInt(x)) * @cos(theta) + @as(f64, @floatFromInt(y)) * @sin(theta);
                const rho_idx: usize = @intFromFloat(@floor((rho + max_rho) / rho_step));
                if (rho_idx < num_rho) {
                    accumulator[rho_idx * num_theta + t] += 1;
                }
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Histogram Operations
// ═══════════════════════════════════════════════════════════════════

pub fn histogram(input: []const f64, bins: []f64, num_bins: usize, n: usize) void {
    for (0..num_bins) |i| bins[i] = 0;
    for (0..n) |i| {
        var bin: usize = @intFromFloat(@floor(input[i] * @as(f64, @floatFromInt(num_bins))));
        if (bin >= num_bins) bin = num_bins - 1;
        bins[bin] += 1;
    }
}

pub fn histogramEqualize(input: []const f64, output: []f64, n: usize) void {
    // Build histogram (256 bins for [0,1] range)
    var hist: [256]f64 = [_]f64{0} ** 256;
    for (0..n) |i| {
        var bin: usize = @intFromFloat(@floor(input[i] * 255.0));
        if (bin > 255) bin = 255;
        hist[bin] += 1;
    }

    // CDF
    var cdf: [256]f64 = undefined;
    cdf[0] = hist[0];
    for (1..256) |i| cdf[i] = cdf[i - 1] + hist[i];

    // Normalize
    const cdf_min = cdf[0];
    const nf = @as(f64, @floatFromInt(n));
    for (0..n) |i| {
        var bin: usize = @intFromFloat(@floor(input[i] * 255.0));
        if (bin > 255) bin = 255;
        output[i] = (cdf[bin] - cdf_min) / (nf - cdf_min);
    }
}

// ═══════════════════════════════════════════════════════════════════
// Image Thresholding
// ═══════════════════════════════════════════════════════════════════

pub fn otsuThreshold(input: []const f64, n: usize) f64 {
    var hist: [256]f64 = [_]f64{0} ** 256;
    for (0..n) |i| {
        var bin: usize = @intFromFloat(@floor(input[i] * 255.0));
        if (bin > 255) bin = 255;
        hist[bin] += 1;
    }

    const nf = @as(f64, @floatFromInt(n));
    var best_thresh: f64 = 0;
    var best_var: f64 = 0;

    var w0: f64 = 0;
    var sum0: f64 = 0;
    var total_sum: f64 = 0;
    for (0..256) |i| total_sum += @as(f64, @floatFromInt(i)) * hist[i];

    for (0..256) |t| {
        w0 += hist[t];
        if (w0 == 0) continue;
        const w1 = nf - w0;
        if (w1 == 0) break;

        sum0 += @as(f64, @floatFromInt(t)) * hist[t];
        const m0 = sum0 / w0;
        const m1 = (total_sum - sum0) / w1;
        const between_var = w0 * w1 * (m0 - m1) * (m0 - m1);

        if (between_var > best_var) {
            best_var = between_var;
            best_thresh = @as(f64, @floatFromInt(t)) / 255.0;
        }
    }
    return best_thresh;
}

pub fn threshold(input: []const f64, output: []f64, n: usize, thresh: f64) void {
    for (0..n) |i| {
        output[i] = if (input[i] >= thresh) 1.0 else 0.0;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Image Resize (Bilinear Interpolation)
// ═══════════════════════════════════════════════════════════════════

pub fn bilinearResize(input: []const f64, output: []f64, in_w: usize, in_h: usize, out_w: usize, out_h: usize) void {
    const x_ratio = @as(f64, @floatFromInt(in_w - 1)) / @as(f64, @floatFromInt(out_w - 1));
    const y_ratio = @as(f64, @floatFromInt(in_h - 1)) / @as(f64, @floatFromInt(out_h - 1));

    for (0..out_h) |y| {
        for (0..out_w) |x| {
            const gx = @as(f64, @floatFromInt(x)) * x_ratio;
            const gy = @as(f64, @floatFromInt(y)) * y_ratio;
            const gxi: usize = @intFromFloat(@floor(gx));
            const gyi: usize = @intFromFloat(@floor(gy));
            const fx = gx - @as(f64, @floatFromInt(gxi));
            const fy = gy - @as(f64, @floatFromInt(gyi));

            const x1 = @min(gxi + 1, in_w - 1);
            const y1 = @min(gyi + 1, in_h - 1);

            const c00 = input[gyi * in_w + gxi];
            const c10 = input[gyi * in_w + x1];
            const c01 = input[y1 * in_w + gxi];
            const c11 = input[y1 * in_w + x1];

            output[y * out_w + x] = c00 * (1 - fx) * (1 - fy) + c10 * fx * (1 - fy) + c01 * (1 - fx) * fy + c11 * fx * fy;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "gaussian blur preserves mean" {
    var input: [25]f64 = undefined;
    for (0..25) |i| input[i] = 1.0;
    var output: [25]f64 = undefined;
    gaussianBlur5x5(&input, &output, 5, 5);
    try testing.expectApproxEqAbs(output[12], 1.0, 0.1);
}

test "dilate expands" {
    var input = [_]f64{
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
        0, 0, 1, 0, 0,
        0, 0, 0, 0, 0,
        0, 0, 0, 0, 0,
    };
    var output: [25]f64 = undefined;
    dilate(&input, &output, 5, 5);
    try testing.expectApproxEqAbs(output[12], 1.0, 1e-10); // center
    try testing.expectApproxEqAbs(output[7], 1.0, 1e-10); // above
    try testing.expectApproxEqAbs(output[11], 1.0, 1e-10); // left
}

test "erode shrinks" {
    var input: [25]f64 = undefined;
    for (0..25) |i| input[i] = 1.0;
    input[0] = 0; // one zero pixel
    var output: [25]f64 = undefined;
    erode(&input, &output, 5, 5);
    try testing.expectApproxEqAbs(output[0], 0.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 0.0, 1e-10); // neighbor also eroded
}

test "threshold" {
    const input = [_]f64{ 0.1, 0.5, 0.9, 0.3 };
    var output: [4]f64 = undefined;
    threshold(&input, &output, 4, 0.5);
    try testing.expectApproxEqAbs(output[0], 0.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 1.0, 1e-10);
    try testing.expectApproxEqAbs(output[2], 1.0, 1e-10);
}

test "histogram" {
    const input = [_]f64{ 0.1, 0.2, 0.3, 0.9 };
    var bins: [4]f64 = undefined;
    histogram(&input, &bins, 4, 4);
    try testing.expectApproxEqAbs(bins[0], 3.0, 1e-10); // 0.1, 0.2, 0.3 in first quarter
    try testing.expectApproxEqAbs(bins[3], 1.0, 1e-10); // 0.9 in last quarter
}

test "otsu threshold" {
    // Bimodal distribution
    var input: [100]f64 = undefined;
    for (0..50) |i| input[i] = 0.1;
    for (50..100) |i| input[i] = 0.9;
    const thresh = otsuThreshold(&input, 100);
    try testing.expect(thresh > 0.2 and thresh < 0.8);
}

test "bilinear resize identity" {
    const input = [_]f64{ 1, 2, 3, 4 };
    var output: [4]f64 = undefined;
    bilinearResize(&input, &output, 2, 2, 2, 2);
    try testing.expectApproxEqAbs(output[0], 1.0, 1e-10);
    try testing.expectApproxEqAbs(output[3], 4.0, 1e-10);
}

test "double threshold" {
    const input = [_]f64{ 10, 50, 100, 200 };
    var output: [4]f64 = undefined;
    doubleThreshold(&input, &output, 4, 30.0, 150.0);
    try testing.expectApproxEqAbs(output[0], 0.0, 1e-10);
    try testing.expectApproxEqAbs(output[1], 128.0, 1e-10);
    try testing.expectApproxEqAbs(output[2], 128.0, 1e-10);
    try testing.expectApproxEqAbs(output[3], 255.0, 1e-10);
}

test "harris response" {
    // Uniform image should have zero response
    var input: [25]f64 = undefined;
    for (0..25) |i| input[i] = 0.5;
    var response: [25]f64 = [_]f64{0} ** 25;
    harrisResponse(&input, &response, 5, 5, 0.04);
    try testing.expectApproxEqAbs(response[12], 0.0, 1e-10);
}
