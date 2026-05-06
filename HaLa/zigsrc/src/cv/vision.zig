const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Feature Detection — ORB-like keypoints
// ═══════════════════════════════════════════════════════════════════

pub const Keypoint = struct {
    x: usize,
    y: usize,
    response: f64,
    angle: f64,
};

pub fn fastCornerDetect(image: []const f64, w: usize, h: usize, threshold_val: f64, corners: []Keypoint) usize {
    var count: usize = 0;
    const offsets = [16][2]i64{
        .{ 0, -3 }, .{ 1, -3 }, .{ 2, -2 }, .{ 3, -1 },
        .{ 3, 0 },  .{ 3, 1 },  .{ 2, 2 },  .{ 1, 3 },
        .{ 0, 3 },  .{ -1, 3 }, .{ -2, 2 }, .{ -3, 1 },
        .{ -3, 0 }, .{ -3, -1 }, .{ -2, -2 }, .{ -1, -3 },
    };

    for (3..h - 3) |y| {
        for (3..w - 3) |x| {
            const center = image[y * w + x];
            var brighter: usize = 0;
            var darker: usize = 0;

            for (offsets) |off| {
                const ny: usize = @intCast(@as(i64, @intCast(y)) + off[1]);
                const nx: usize = @intCast(@as(i64, @intCast(x)) + off[0]);
                const val = image[ny * w + nx];
                if (val > center + threshold_val) brighter += 1;
                if (val < center - threshold_val) darker += 1;
            }

            if (brighter >= 9 or darker >= 9) {
                if (count < corners.len) {
                    corners[count] = .{ .x = x, .y = y, .response = @as(f64, @floatFromInt(@max(brighter, darker))), .angle = 0 };
                    count += 1;
                }
            }
        }
    }
    return count;
}

// ═══════════════════════════════════════════════════════════════════
// Optical Flow — Lucas-Kanade
// ═══════════════════════════════════════════════════════════════════

pub fn lucasKanadeFlow(
    img1: []const f64,
    img2: []const f64,
    w: usize,
    h: usize,
    points_x: []const f64,
    points_y: []const f64,
    flow_x: []f64,
    flow_y: []f64,
    num_points: usize,
    win_size: usize,
) void {
    const half = @as(i64, @intCast(win_size / 2));

    for (0..num_points) |p| {
        const px: i64 = @intFromFloat(points_x[p]);
        const py: i64 = @intFromFloat(points_y[p]);

        var sum_ixx: f64 = 0;
        var sum_iyy: f64 = 0;
        var sum_ixy: f64 = 0;
        var sum_ixt: f64 = 0;
        var sum_iyt: f64 = 0;

        var dy: i64 = -half;
        while (dy <= half) : (dy += 1) {
            var dx: i64 = -half;
            while (dx <= half) : (dx += 1) {
                const cy = py + dy;
                const cx = px + dx;
                if (cy < 1 or cy >= @as(i64, @intCast(h)) - 1 or cx < 1 or cx >= @as(i64, @intCast(w)) - 1) continue;

                const uy: usize = @intCast(cy);
                const ux: usize = @intCast(cx);

                const ix = (img1[uy * w + ux + 1] - img1[uy * w + ux - 1]) / 2.0;
                const iy = (img1[(uy + 1) * w + ux] - img1[(uy - 1) * w + ux]) / 2.0;
                const it = img2[uy * w + ux] - img1[uy * w + ux];

                sum_ixx += ix * ix;
                sum_iyy += iy * iy;
                sum_ixy += ix * iy;
                sum_ixt += ix * it;
                sum_iyt += iy * it;
            }
        }

        const det = sum_ixx * sum_iyy - sum_ixy * sum_ixy;
        if (@abs(det) > 1e-10) {
            flow_x[p] = -(sum_iyy * sum_ixt - sum_ixy * sum_iyt) / det;
            flow_y[p] = -(sum_ixx * sum_iyt - sum_ixy * sum_ixt) / det;
        } else {
            flow_x[p] = 0;
            flow_y[p] = 0;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Template Matching (NCC)
// ═══════════════════════════════════════════════════════════════════

pub fn templateMatchNCC(
    image: []const f64,
    img_w: usize,
    img_h: usize,
    tmpl: []const f64,
    tmpl_w: usize,
    tmpl_h: usize,
    result: []f64,
) void {
    // Template mean
    var tmpl_mean: f64 = 0;
    const tmpl_n = tmpl_w * tmpl_h;
    for (0..tmpl_n) |i| tmpl_mean += tmpl[i];
    tmpl_mean /= @as(f64, @floatFromInt(tmpl_n));

    const res_w = img_w - tmpl_w + 1;
    const res_h = img_h - tmpl_h + 1;

    for (0..res_h) |y| {
        for (0..res_w) |x| {
            var patch_mean: f64 = 0;
            for (0..tmpl_h) |ty| {
                for (0..tmpl_w) |tx| {
                    patch_mean += image[(y + ty) * img_w + (x + tx)];
                }
            }
            patch_mean /= @as(f64, @floatFromInt(tmpl_n));

            var num: f64 = 0;
            var den_a: f64 = 0;
            var den_b: f64 = 0;
            for (0..tmpl_h) |ty| {
                for (0..tmpl_w) |tx| {
                    const a = image[(y + ty) * img_w + (x + tx)] - patch_mean;
                    const b = tmpl[ty * tmpl_w + tx] - tmpl_mean;
                    num += a * b;
                    den_a += a * a;
                    den_b += b * b;
                }
            }
            const den = @sqrt(den_a * den_b);
            result[y * res_w + x] = if (den > 1e-10) num / den else 0;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Stereo Disparity (Block Matching)
// ═══════════════════════════════════════════════════════════════════

pub fn stereoBlockMatch(
    left: []const f64,
    right: []const f64,
    disparity: []f64,
    w: usize,
    h: usize,
    block_size: usize,
    max_disp: usize,
) void {
    const half = block_size / 2;
    for (half..h - half) |y| {
        for (half + max_disp..w - half) |x| {
            var best_d: usize = 0;
            var best_sad: f64 = math.inf(f64);

            for (0..max_disp) |d| {
                var sad: f64 = 0;
                for (0..block_size) |by| {
                    for (0..block_size) |bx| {
                        const ly = y - half + by;
                        const lx = x - half + bx;
                        const rx = lx - d;
                        sad += @abs(left[ly * w + lx] - right[ly * w + rx]);
                    }
                }
                if (sad < best_sad) {
                    best_sad = sad;
                    best_d = d;
                }
            }
            disparity[y * w + x] = @as(f64, @floatFromInt(best_d));
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Color Space Conversion
// ═══════════════════════════════════════════════════════════════════

pub fn rgbToHsv(r: f64, g: f64, b: f64) struct { h: f64, s: f64, v: f64 } {
    const max_c = @max(r, @max(g, b));
    const min_c = @min(r, @min(g, b));
    const delta = max_c - min_c;

    var h: f64 = 0;
    if (delta > 0) {
        if (max_c == r) {
            h = 60.0 * @mod((g - b) / delta, 6.0);
        } else if (max_c == g) {
            h = 60.0 * ((b - r) / delta + 2.0);
        } else {
            h = 60.0 * ((r - g) / delta + 4.0);
        }
    }
    const s = if (max_c > 0) delta / max_c else 0;
    return .{ .h = h, .s = s, .v = max_c };
}

pub fn rgbToGray(r: f64, g: f64, b: f64) f64 {
    return 0.299 * r + 0.587 * g + 0.114 * b;
}

// ═══════════════════════════════════════════════════════════════════
// Connected Components (simple 4-connected)
// ═══════════════════════════════════════════════════════════════════

pub fn connectedComponents(binary: []const f64, labels: []i32, w: usize, h: usize) i32 {
    for (0..w * h) |i| labels[i] = 0;
    var current_label: i32 = 0;

    for (0..h) |y| {
        for (0..w) |x| {
            const idx = y * w + x;
            if (binary[idx] > 0.5 and labels[idx] == 0) {
                current_label += 1;
                // BFS flood fill using labels array as visited marker
                var queue: [1024]usize = undefined;
                var front: usize = 0;
                var back: usize = 0;
                queue[back] = idx;
                back += 1;
                labels[idx] = current_label;

                while (front < back) {
                    const ci = queue[front];
                    front += 1;
                    const cx = ci % w;
                    const cy = ci / w;

                    const neighbors = [4][2]i64{ .{ 0, -1 }, .{ 0, 1 }, .{ -1, 0 }, .{ 1, 0 } };
                    for (neighbors) |n| {
                        const nx_s = @as(i64, @intCast(cx)) + n[0];
                        const ny_s = @as(i64, @intCast(cy)) + n[1];
                        if (nx_s >= 0 and nx_s < @as(i64, @intCast(w)) and ny_s >= 0 and ny_s < @as(i64, @intCast(h))) {
                            const ni: usize = @intCast(@as(i64, @intCast(ny_s)) * @as(i64, @intCast(w)) + nx_s);
                            if (binary[ni] > 0.5 and labels[ni] == 0) {
                                labels[ni] = current_label;
                                if (back < queue.len) {
                                    queue[back] = ni;
                                    back += 1;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return current_label;
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "rgb to hsv" {
    const hsv = rgbToHsv(1.0, 0.0, 0.0);
    try testing.expectApproxEqAbs(hsv.h, 0.0, 1e-10);
    try testing.expectApproxEqAbs(hsv.s, 1.0, 1e-10);
    try testing.expectApproxEqAbs(hsv.v, 1.0, 1e-10);
}

test "rgb to gray" {
    try testing.expectApproxEqAbs(rgbToGray(1, 1, 1), 1.0, 1e-10);
    try testing.expectApproxEqAbs(rgbToGray(0, 0, 0), 0.0, 1e-10);
}

test "connected components" {
    const binary = [_]f64{
        1, 1, 0, 0, 1,
        1, 0, 0, 0, 1,
        0, 0, 0, 0, 0,
        0, 0, 1, 1, 0,
        0, 0, 1, 1, 0,
    };
    var labels: [25]i32 = undefined;
    const num = connectedComponents(&binary, &labels, 5, 5);
    try testing.expectEqual(num, 3); // 3 connected components
}

test "template match NCC perfect" {
    const image = [_]f64{
        0, 0, 0, 0,
        0, 1, 2, 0,
        0, 3, 4, 0,
        0, 0, 0, 0,
    };
    const tmpl = [_]f64{ 1, 2, 3, 4 };
    var result: [9]f64 = undefined;
    templateMatchNCC(&image, 4, 4, &tmpl, 2, 2, &result);
    // Best match should be at (1,1)
    try testing.expect(result[1 * 3 + 1] > 0.99);
}

test "fast corner detect on uniform" {
    var image: [100]f64 = undefined;
    for (0..100) |i| image[i] = 0.5;
    var corners: [10]Keypoint = undefined;
    const count = fastCornerDetect(&image, 10, 10, 0.1, &corners);
    try testing.expectEqual(count, 0); // no corners in uniform image
}
