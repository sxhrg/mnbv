const std = @import("std");
const math = std.math;
const testing = std.testing;

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

/// 3x3 row-major matrix.
pub const Mat3 = struct {
    data: [9]f64,

    pub fn identity() Mat3 {
        return .{ .data = .{
            1, 0, 0,
            0, 1, 0,
            0, 0, 1,
        } };
    }

    /// Access element at (row, col).
    pub fn at(self: Mat3, row: usize, col: usize) f64 {
        return self.data[row * 3 + col];
    }

    pub fn setAt(self: *Mat3, row: usize, col: usize, v: f64) void {
        self.data[row * 3 + col] = v;
    }
};

/// 4x4 row-major homogeneous transformation matrix.
pub const Mat4 = struct {
    data: [16]f64,

    pub fn identity() Mat4 {
        return .{ .data = .{
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1,
        } };
    }

    pub fn at(self: Mat4, row: usize, col: usize) f64 {
        return self.data[row * 4 + col];
    }

    pub fn setAt(self: *Mat4, row: usize, col: usize, v: f64) void {
        self.data[row * 4 + col] = v;
    }
};

pub const Vec3 = struct {
    x: f64,
    y: f64,
    z: f64,

    pub fn zero() Vec3 {
        return .{ .x = 0, .y = 0, .z = 0 };
    }
};

pub const Quaternion = struct {
    w: f64,
    x: f64,
    y: f64,
    z: f64,

    pub fn identity() Quaternion {
        return .{ .w = 1, .x = 0, .y = 0, .z = 0 };
    }

    pub fn norm(self: Quaternion) f64 {
        return math.sqrt(self.w * self.w + self.x * self.x + self.y * self.y + self.z * self.z);
    }

    pub fn normalized(self: Quaternion) Quaternion {
        const n = self.norm();
        if (n < 1e-12) return Quaternion.identity();
        return .{ .w = self.w / n, .x = self.x / n, .y = self.y / n, .z = self.z / n };
    }
};

/// Denavit-Hartenberg parameters for a single joint.
pub const DHParam = struct {
    theta: f64, // joint angle (rad)
    d: f64, // link offset
    a: f64, // link length
    alpha: f64, // link twist (rad)
};

// ---------------------------------------------------------------------------
// Rotation matrices
// ---------------------------------------------------------------------------

/// Rotation matrix around the X axis by `angle` radians.
pub fn rotX(angle: f64) Mat3 {
    const c = math.cos(angle);
    const s = math.sin(angle);
    return .{ .data = .{
        1, 0,  0,
        0, c, -s,
        0, s,  c,
    } };
}

/// Rotation matrix around the Y axis by `angle` radians.
pub fn rotY(angle: f64) Mat3 {
    const c = math.cos(angle);
    const s = math.sin(angle);
    return .{ .data = .{
         c, 0, s,
         0, 1, 0,
        -s, 0, c,
    } };
}

/// Rotation matrix around the Z axis by `angle` radians.
pub fn rotZ(angle: f64) Mat3 {
    const c = math.cos(angle);
    const s = math.sin(angle);
    return .{ .data = .{
        c, -s, 0,
        s,  c, 0,
        0,  0, 1,
    } };
}

// ---------------------------------------------------------------------------
// Matrix multiplication
// ---------------------------------------------------------------------------

/// Multiply two 3x3 matrices.
pub fn mat3Mul(a: Mat3, b: Mat3) Mat3 {
    var result: Mat3 = .{ .data = .{0} ** 9 };
    for (0..3) |i| {
        for (0..3) |j| {
            var sum: f64 = 0;
            for (0..3) |k| {
                sum += a.at(i, k) * b.at(k, j);
            }
            result.setAt(i, j, sum);
        }
    }
    return result;
}

/// Multiply two 4x4 matrices.
pub fn mat4Mul(a: Mat4, b: Mat4) Mat4 {
    var result: Mat4 = .{ .data = .{0} ** 16 };
    for (0..4) |i| {
        for (0..4) |j| {
            var sum: f64 = 0;
            for (0..4) |k| {
                sum += a.at(i, k) * b.at(k, j);
            }
            result.setAt(i, j, sum);
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Homogeneous transforms
// ---------------------------------------------------------------------------

/// Build a 4x4 homogeneous transformation from a 3x3 rotation and a Vec3 translation.
pub fn homogeneous(rot: Mat3, t: Vec3) Mat4 {
    return .{ .data = .{
        rot.data[0], rot.data[1], rot.data[2], t.x,
        rot.data[3], rot.data[4], rot.data[5], t.y,
        rot.data[6], rot.data[7], rot.data[8], t.z,
        0,           0,           0,           1,
    } };
}

/// Compute the 4x4 Denavit-Hartenberg transformation for one joint.
pub fn dhTransform(theta: f64, d: f64, a: f64, alpha: f64) Mat4 {
    const ct = math.cos(theta);
    const st = math.sin(theta);
    const ca = math.cos(alpha);
    const sa = math.sin(alpha);
    return .{ .data = .{
        ct, -st * ca,  st * sa, a * ct,
        st,  ct * ca, -ct * sa, a * st,
        0,   sa,       ca,      d,
        0,   0,        0,       1,
    } };
}

/// Chain `n_joints` DH transforms to compute the end-effector pose.
pub fn forwardKinematics(dh_params: []const DHParam, n_joints: usize) Mat4 {
    var result = Mat4.identity();
    const count = @min(n_joints, dh_params.len);
    for (0..count) |i| {
        const p = dh_params[i];
        const t = dhTransform(p.theta, p.d, p.a, p.alpha);
        result = mat4Mul(result, t);
    }
    return result;
}

// ---------------------------------------------------------------------------
// Quaternion operations
// ---------------------------------------------------------------------------

/// Extract a unit quaternion from a 3x3 rotation matrix using Shepperd's method.
pub fn quaternionFromRotMat(r: Mat3) Quaternion {
    const trace = r.at(0, 0) + r.at(1, 1) + r.at(2, 2);
    var q: Quaternion = undefined;

    if (trace > 0) {
        const s = 0.5 / math.sqrt(trace + 1.0);
        q.w = 0.25 / s;
        q.x = (r.at(2, 1) - r.at(1, 2)) * s;
        q.y = (r.at(0, 2) - r.at(2, 0)) * s;
        q.z = (r.at(1, 0) - r.at(0, 1)) * s;
    } else if (r.at(0, 0) > r.at(1, 1) and r.at(0, 0) > r.at(2, 2)) {
        const s = 2.0 * math.sqrt(1.0 + r.at(0, 0) - r.at(1, 1) - r.at(2, 2));
        q.w = (r.at(2, 1) - r.at(1, 2)) / s;
        q.x = 0.25 * s;
        q.y = (r.at(0, 1) + r.at(1, 0)) / s;
        q.z = (r.at(0, 2) + r.at(2, 0)) / s;
    } else if (r.at(1, 1) > r.at(2, 2)) {
        const s = 2.0 * math.sqrt(1.0 + r.at(1, 1) - r.at(0, 0) - r.at(2, 2));
        q.w = (r.at(0, 2) - r.at(2, 0)) / s;
        q.x = (r.at(0, 1) + r.at(1, 0)) / s;
        q.y = 0.25 * s;
        q.z = (r.at(1, 2) + r.at(2, 1)) / s;
    } else {
        const s = 2.0 * math.sqrt(1.0 + r.at(2, 2) - r.at(0, 0) - r.at(1, 1));
        q.w = (r.at(1, 0) - r.at(0, 1)) / s;
        q.x = (r.at(0, 2) + r.at(2, 0)) / s;
        q.y = (r.at(1, 2) + r.at(2, 1)) / s;
        q.z = 0.25 * s;
    }
    return q.normalized();
}

/// Convert a unit quaternion to a 3x3 rotation matrix.
pub fn quaternionToRotMat(q: Quaternion) Mat3 {
    const w = q.w;
    const x = q.x;
    const y = q.y;
    const z = q.z;
    return .{ .data = .{
        1 - 2 * (y * y + z * z), 2 * (x * y - z * w),     2 * (x * z + y * w),
        2 * (x * y + z * w),     1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
        2 * (x * z - y * w),     2 * (y * z + x * w),     1 - 2 * (x * x + y * y),
    } };
}

/// Hamilton product of two quaternions.
pub fn quaternionMul(a: Quaternion, b: Quaternion) Quaternion {
    return .{
        .w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        .x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        .y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        .z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
    };
}

/// Spherical linear interpolation between two unit quaternions.
pub fn slerp(q1: Quaternion, q2_in: Quaternion, t: f64) Quaternion {
    var dot = q1.w * q2_in.w + q1.x * q2_in.x + q1.y * q2_in.y + q1.z * q2_in.z;

    // Ensure shortest path.
    var q2 = q2_in;
    if (dot < 0) {
        q2 = .{ .w = -q2.w, .x = -q2.x, .y = -q2.y, .z = -q2.z };
        dot = -dot;
    }

    if (dot > 0.9995) {
        // Linear interpolation for very close quaternions.
        const result: Quaternion = .{
            .w = q1.w + t * (q2.w - q1.w),
            .x = q1.x + t * (q2.x - q1.x),
            .y = q1.y + t * (q2.y - q1.y),
            .z = q1.z + t * (q2.z - q1.z),
        };
        return result.normalized();
    }

    const theta_0 = math.acos(dot);
    const theta = theta_0 * t;
    const sin_theta = math.sin(theta);
    const sin_theta_0 = math.sin(theta_0);

    const s1 = math.cos(theta) - dot * sin_theta / sin_theta_0;
    const s2 = sin_theta / sin_theta_0;

    const result: Quaternion = .{
        .w = s1 * q1.w + s2 * q2.w,
        .x = s1 * q1.x + s2 * q2.x,
        .y = s1 * q1.y + s2 * q2.y,
        .z = s1 * q1.z + s2 * q2.z,
    };
    return result.normalized();
}

// ---------------------------------------------------------------------------
// 2-link planar inverse kinematics
// ---------------------------------------------------------------------------

pub const IK2DResult = struct {
    theta1: f64,
    theta2: f64,
    reachable: bool,
};

/// Analytical inverse kinematics for a 2-link planar arm.
/// Returns the elbow-up solution. Sets `reachable = false` if target is out of workspace.
pub fn inverseKinematics2D(L1: f64, L2: f64, x: f64, y: f64) IK2DResult {
    const dist_sq = x * x + y * y;
    const dist = math.sqrt(dist_sq);

    if (dist > L1 + L2 or dist < @abs(L1 - L2)) {
        return .{ .theta1 = 0, .theta2 = 0, .reachable = false };
    }

    const cos_theta2 = (dist_sq - L1 * L1 - L2 * L2) / (2.0 * L1 * L2);
    const theta2 = math.acos(std.math.clamp(cos_theta2, -1.0, 1.0));

    const k1 = L1 + L2 * math.cos(theta2);
    const k2 = L2 * math.sin(theta2);
    const theta1 = math.atan2(y, x) - math.atan2(k2, k1);

    return .{ .theta1 = theta1, .theta2 = theta2, .reachable = true };
}

// ---------------------------------------------------------------------------
// 2-link Jacobian
// ---------------------------------------------------------------------------

pub const Jacobian2D = struct {
    /// 2x2 Jacobian stored row-major: [[dx/dtheta1, dx/dtheta2], [dy/dtheta1, dy/dtheta2]]
    data: [4]f64,
};

/// Compute the 2x2 Jacobian of a 2-link planar arm.
pub fn jacobian2D(L1: f64, L2: f64, theta1: f64, theta2: f64) Jacobian2D {
    const c1 = math.cos(theta1);
    const s1 = math.sin(theta1);
    const c12 = math.cos(theta1 + theta2);
    const s12 = math.sin(theta1 + theta2);

    return .{ .data = .{
        -L1 * s1 - L2 * s12, -L2 * s12,
         L1 * c1 + L2 * c12,  L2 * c12,
    } };
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

const eps = 1e-9;

fn expectApprox(expected: f64, actual: f64) !void {
    try testing.expectApproxEqAbs(expected, actual, eps);
}

test "rotX identity at 0" {
    const r = rotX(0);
    const id = Mat3.identity();
    for (0..9) |i| {
        try expectApprox(id.data[i], r.data[i]);
    }
}

test "rotation composition: rotZ(a) * rotZ(b) == rotZ(a+b)" {
    const a = 0.3;
    const b = 0.7;
    const ra = rotZ(a);
    const rb = rotZ(b);
    const composed = mat3Mul(ra, rb);
    const direct = rotZ(a + b);
    for (0..9) |i| {
        try expectApprox(direct.data[i], composed.data[i]);
    }
}

test "rotation composition: rotX * rotY" {
    const rx = rotX(math.pi / 4.0);
    const ry = rotY(math.pi / 6.0);
    const m = mat3Mul(rx, ry);
    // Verify orthogonality: M * M^T == I
    var mt: Mat3 = undefined;
    for (0..3) |i| {
        for (0..3) |j| {
            mt.data[i * 3 + j] = m.data[j * 3 + i];
        }
    }
    const product = mat3Mul(m, mt);
    const id = Mat3.identity();
    for (0..9) |i| {
        try expectApprox(id.data[i], product.data[i]);
    }
}

test "DH transform: identity when all params zero" {
    const t = dhTransform(0, 0, 0, 0);
    const id = Mat4.identity();
    for (0..16) |i| {
        try expectApprox(id.data[i], t.data[i]);
    }
}

test "forwardKinematics: single joint" {
    const params = [_]DHParam{
        .{ .theta = math.pi / 2.0, .d = 0, .a = 1.0, .alpha = 0 },
    };
    const fk = forwardKinematics(&params, 1);
    // End-effector should be at (0, 1, 0) with 90-degree rotation about Z.
    try expectApprox(0.0, fk.at(0, 3));
    try expectApprox(1.0, fk.at(1, 3));
    try expectApprox(0.0, fk.at(2, 3));
}

test "quaternion roundtrip: rotMat -> quat -> rotMat" {
    const angle = 1.23;
    const original = rotY(angle);
    const q = quaternionFromRotMat(original);
    const recovered = quaternionToRotMat(q);
    for (0..9) |i| {
        try expectApprox(original.data[i], recovered.data[i]);
    }
}

test "quaternion multiplication matches rotation composition" {
    const rx = rotX(0.5);
    const rz = rotZ(0.8);
    const composed = mat3Mul(rx, rz);

    const qx = quaternionFromRotMat(rx);
    const qz = quaternionFromRotMat(rz);
    const qc = quaternionMul(qx, qz);
    const from_q = quaternionToRotMat(qc);

    for (0..9) |i| {
        try expectApprox(composed.data[i], from_q.data[i]);
    }
}

test "slerp endpoints" {
    const q1 = quaternionFromRotMat(rotZ(0));
    const q2 = quaternionFromRotMat(rotZ(math.pi / 2.0));

    const s0 = slerp(q1, q2, 0.0);
    try expectApprox(q1.w, s0.w);
    try expectApprox(q1.x, s0.x);
    try expectApprox(q1.y, s0.y);
    try expectApprox(q1.z, s0.z);

    const s1 = slerp(q1, q2, 1.0);
    // May differ by sign; compare rotation matrices.
    const r1 = quaternionToRotMat(q2);
    const r2 = quaternionToRotMat(s1);
    for (0..9) |i| {
        try expectApprox(r1.data[i], r2.data[i]);
    }
}

test "2D IK: reachable target" {
    const L1 = 1.0;
    const L2 = 1.0;
    const target_x = 1.0;
    const target_y = 1.0;
    const result = inverseKinematics2D(L1, L2, target_x, target_y);
    try testing.expect(result.reachable);

    // Verify FK matches target.
    const x = L1 * math.cos(result.theta1) + L2 * math.cos(result.theta1 + result.theta2);
    const y = L1 * math.sin(result.theta1) + L2 * math.sin(result.theta1 + result.theta2);
    try expectApprox(target_x, x);
    try expectApprox(target_y, y);
}

test "2D IK: unreachable target" {
    const result = inverseKinematics2D(1.0, 1.0, 5.0, 0.0);
    try testing.expect(!result.reachable);
}

test "2D Jacobian: numerical check" {
    const L1 = 1.0;
    const L2 = 0.8;
    const t1 = 0.5;
    const t2 = 0.3;
    const j = jacobian2D(L1, L2, t1, t2);

    const delta = 1e-6;
    const fk = struct {
        fn x(l1: f64, l2: f64, a1: f64, a2: f64) f64 {
            return l1 * math.cos(a1) + l2 * math.cos(a1 + a2);
        }
        fn y(l1: f64, l2: f64, a1: f64, a2: f64) f64 {
            return l1 * math.sin(a1) + l2 * math.sin(a1 + a2);
        }
    };

    const dx_dt1 = (fk.x(L1, L2, t1 + delta, t2) - fk.x(L1, L2, t1 - delta, t2)) / (2.0 * delta);
    const dx_dt2 = (fk.x(L1, L2, t1, t2 + delta) - fk.x(L1, L2, t1, t2 - delta)) / (2.0 * delta);
    const dy_dt1 = (fk.y(L1, L2, t1 + delta, t2) - fk.y(L1, L2, t1 - delta, t2)) / (2.0 * delta);
    const dy_dt2 = (fk.y(L1, L2, t1, t2 + delta) - fk.y(L1, L2, t1, t2 - delta)) / (2.0 * delta);

    try testing.expectApproxEqAbs(dx_dt1, j.data[0], 1e-5);
    try testing.expectApproxEqAbs(dx_dt2, j.data[1], 1e-5);
    try testing.expectApproxEqAbs(dy_dt1, j.data[2], 1e-5);
    try testing.expectApproxEqAbs(dy_dt2, j.data[3], 1e-5);
}
