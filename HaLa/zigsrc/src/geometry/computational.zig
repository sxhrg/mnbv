// =============================================================================
// HaLa Computational Geometry Module
// Self-contained computational geometry library using only std.
// =============================================================================

const std = @import("std");
const math = std.math;
const testing = std.testing;
const sort = std.sort;
const Allocator = std.mem.Allocator;

// ---------------------------------------------------------------------------
// 1. Point / Vector Types
// ---------------------------------------------------------------------------

pub const Point2D = struct {
    x: f64,
    y: f64,

    pub fn eql(self: Point2D, other: Point2D) bool {
        return self.x == other.x and self.y == other.y;
    }

    pub fn sub(self: Point2D, other: Point2D) Point2D {
        return .{ .x = self.x - other.x, .y = self.y - other.y };
    }
};

pub const Point3D = struct {
    x: f64,
    y: f64,
    z: f64,

    pub fn eql(self: Point3D, other: Point3D) bool {
        return self.x == other.x and self.y == other.y and self.z == other.z;
    }
};

/// Result of a circumcircle computation.
pub const Circle = struct {
    center: Point2D,
    radius: f64,
};

/// A triangle defined by three vertex indices.
pub const Triangle = struct {
    a: usize,
    b: usize,
    c: usize,
};

/// Orientation enum for the orientation test.
pub const Orientation = enum {
    collinear,
    clockwise,
    counterclockwise,
};

// ---------------------------------------------------------------------------
// 2-3. Distance Functions
// ---------------------------------------------------------------------------

/// Euclidean distance between two 2D points.
pub fn distance2D(a: Point2D, b: Point2D) f64 {
    const dx = a.x - b.x;
    const dy = a.y - b.y;
    return @sqrt(dx * dx + dy * dy);
}

/// Euclidean distance between two 3D points.
pub fn distance3D(a: Point3D, b: Point3D) f64 {
    const dx = a.x - b.x;
    const dy = a.y - b.y;
    const dz = a.z - b.z;
    return @sqrt(dx * dx + dy * dy + dz * dz);
}

// ---------------------------------------------------------------------------
// 4-5. Cross Product and Orientation
// ---------------------------------------------------------------------------

/// 2D cross product of vectors OA and OB: (A-O) x (B-O).
/// Positive => counterclockwise, negative => clockwise, zero => collinear.
pub fn cross2D(o: Point2D, a: Point2D, b: Point2D) f64 {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

/// Orientation of the ordered triplet (p, q, r).
pub fn orientation(p: Point2D, q: Point2D, r: Point2D) Orientation {
    const val = cross2D(p, q, r);
    if (@abs(val) < 1e-12) return .collinear;
    return if (val > 0) .counterclockwise else .clockwise;
}

// ---------------------------------------------------------------------------
// 6. Convex Hull — Andrew's Monotone Chain O(n log n)
// ---------------------------------------------------------------------------

fn hullCmp(_: void, a: Point2D, b: Point2D) bool {
    if (a.x != b.x) return a.x < b.x;
    return a.y < b.y;
}

/// Computes the convex hull of a set of 2D points using Andrew's monotone chain.
/// Returns a newly allocated slice of hull vertices in counterclockwise order.
/// Caller owns the returned memory.
pub fn convexHull(points: []const Point2D, allocator: Allocator) ![]Point2D {
    const n = points.len;
    if (n < 2) {
        const result = try allocator.alloc(Point2D, n);
        for (0..n) |i| result[i] = points[i];
        return result;
    }

    // Copy and sort
    var sorted = try allocator.alloc(Point2D, n);
    defer allocator.free(sorted);
    @memcpy(sorted, points);
    sort.block(Point2D, sorted, {}, hullCmp);

    var hull = try allocator.alloc(Point2D, 2 * n);
    var k: usize = 0;

    // Lower hull
    for (0..n) |i| {
        while (k >= 2 and cross2D(hull[k - 2], hull[k - 1], sorted[i]) <= 0) {
            k -= 1;
        }
        hull[k] = sorted[i];
        k += 1;
    }

    // Upper hull
    const lower_len = k + 1;
    var i: usize = n - 1;
    while (i > 0) {
        i -= 1;
        while (k >= lower_len and cross2D(hull[k - 2], hull[k - 1], sorted[i]) <= 0) {
            k -= 1;
        }
        hull[k] = sorted[i];
        k += 1;
    }

    k -= 1; // remove the last point (duplicate of first)
    const result = try allocator.alloc(Point2D, k);
    @memcpy(result, hull[0..k]);
    allocator.free(hull);
    return result;
}

// ---------------------------------------------------------------------------
// 7. Polygon Area — Shoelace Formula
// ---------------------------------------------------------------------------

/// Area of a simple polygon given its vertices in order (CW or CCW).
/// Returns the absolute area.
pub fn polygonArea(points: []const Point2D) f64 {
    const n = points.len;
    if (n < 3) return 0.0;
    var area: f64 = 0.0;
    for (0..n) |i| {
        const j = (i + 1) % n;
        area += points[i].x * points[j].y;
        area -= points[j].x * points[i].y;
    }
    return @abs(area) / 2.0;
}

// ---------------------------------------------------------------------------
// 8. Point in Polygon — Ray Casting
// ---------------------------------------------------------------------------

/// Tests whether a point lies inside a simple polygon using ray casting.
pub fn pointInPolygon(point: Point2D, polygon: []const Point2D) bool {
    const n = polygon.len;
    var inside = false;
    var j: usize = n - 1;
    for (0..n) |i| {
        const pi = polygon[i];
        const pj = polygon[j];
        if ((pi.y > point.y) != (pj.y > point.y)) {
            const x_intersect = (pj.x - pi.x) * (point.y - pi.y) / (pj.y - pi.y) + pi.x;
            if (point.x < x_intersect) {
                inside = !inside;
            }
        }
        j = i;
    }
    return inside;
}

// ---------------------------------------------------------------------------
// 9. Segment Intersection
// ---------------------------------------------------------------------------

fn onSegment(p: Point2D, q: Point2D, r: Point2D) bool {
    return q.x <= @max(p.x, r.x) and q.x >= @min(p.x, r.x) and
        q.y <= @max(p.y, r.y) and q.y >= @min(p.y, r.y);
}

/// Tests whether line segments (p1,p2) and (p3,p4) intersect.
pub fn segmentIntersect(p1: Point2D, p2: Point2D, p3: Point2D, p4: Point2D) bool {
    const o1 = orientation(p1, p2, p3);
    const o2 = orientation(p1, p2, p4);
    const o3 = orientation(p3, p4, p1);
    const o4 = orientation(p3, p4, p2);

    // General case
    if (o1 != o2 and o3 != o4) return true;

    // Collinear special cases
    if (o1 == .collinear and onSegment(p1, p3, p2)) return true;
    if (o2 == .collinear and onSegment(p1, p4, p2)) return true;
    if (o3 == .collinear and onSegment(p3, p1, p4)) return true;
    if (o4 == .collinear and onSegment(p3, p2, p4)) return true;

    return false;
}

// ---------------------------------------------------------------------------
// 10. Closest Pair of Points — Divide and Conquer O(n log n)
// ---------------------------------------------------------------------------

fn cmpByX(_: void, a: Point2D, b: Point2D) bool {
    return a.x < b.x;
}

fn cmpByY(_: void, a: Point2D, b: Point2D) bool {
    return a.y < b.y;
}

fn bruteForceClosest(pts: []const Point2D) f64 {
    var min_dist: f64 = math.inf(f64);
    for (0..pts.len) |i| {
        for (i + 1..pts.len) |j| {
            const d = distance2D(pts[i], pts[j]);
            if (d < min_dist) min_dist = d;
        }
    }
    return min_dist;
}

fn closestRec(pts: []Point2D, strip_buf: []Point2D) f64 {
    const n = pts.len;
    if (n <= 3) return bruteForceClosest(pts);

    const mid = n / 2;
    const mid_x = pts[mid].x;

    const dl = closestRec(pts[0..mid], strip_buf);
    const dr = closestRec(pts[mid..n], strip_buf);
    var d = @min(dl, dr);

    // Build strip
    var strip_len: usize = 0;
    for (0..n) |i| {
        if (@abs(pts[i].x - mid_x) < d) {
            strip_buf[strip_len] = pts[i];
            strip_len += 1;
        }
    }

    sort.block(Point2D, strip_buf[0..strip_len], {}, cmpByY);

    for (0..strip_len) |i| {
        var j: usize = i + 1;
        while (j < strip_len and (strip_buf[j].y - strip_buf[i].y) < d) {
            const dist = distance2D(strip_buf[i], strip_buf[j]);
            if (dist < d) d = dist;
            j += 1;
        }
    }

    return d;
}

/// Finds the minimum distance between any pair of points.
/// Caller owns no returned memory (result is a scalar).
pub fn closestPairOfPoints(points: []const Point2D, allocator: Allocator) !f64 {
    const n = points.len;
    if (n < 2) return math.inf(f64);

    var pts = try allocator.alloc(Point2D, n);
    defer allocator.free(pts);
    @memcpy(pts, points);
    sort.block(Point2D, pts, {}, cmpByX);

    var strip = try allocator.alloc(Point2D, n);
    defer allocator.free(strip);

    return closestRec(pts, strip);
}

// ---------------------------------------------------------------------------
// 11. Triangle Area
// ---------------------------------------------------------------------------

/// Area of a triangle from three 2D vertices.
pub fn triangleArea(a: Point2D, b: Point2D, c: Point2D) f64 {
    return @abs(cross2D(a, b, c)) / 2.0;
}

// ---------------------------------------------------------------------------
// 12. Circumcircle
// ---------------------------------------------------------------------------

/// Computes the circumscribed circle of triangle (a, b, c).
/// Returns the center and radius. Returns null if points are collinear.
pub fn circumcircle(a: Point2D, b: Point2D, c: Point2D) ?Circle {
    const ax = a.x;
    const ay = a.y;
    const bx = b.x;
    const by = b.y;
    const cx = c.x;
    const cy = c.y;

    const D = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    if (@abs(D) < 1e-12) return null; // collinear

    const ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / D;
    const uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / D;

    const center = Point2D{ .x = ux, .y = uy };
    const radius = distance2D(center, a);
    return Circle{ .center = center, .radius = radius };
}

// ---------------------------------------------------------------------------
// 13. Line Intersection
// ---------------------------------------------------------------------------

/// Intersection of two lines defined by point + direction vector.
/// Line 1: p1 + t*d1, Line 2: p2 + t*d2.
/// Returns the intersection point, or null if lines are parallel.
pub fn lineIntersection(p1: Point2D, d1: Point2D, p2: Point2D, d2: Point2D) ?Point2D {
    const denom = d1.x * d2.y - d1.y * d2.x;
    if (@abs(denom) < 1e-12) return null; // parallel

    const dx = p2.x - p1.x;
    const dy = p2.y - p1.y;
    const t = (dx * d2.y - dy * d2.x) / denom;

    return Point2D{
        .x = p1.x + t * d1.x,
        .y = p1.y + t * d1.y,
    };
}

// ---------------------------------------------------------------------------
// 14. Delaunay Triangulation — Bowyer-Watson (Incremental)
// ---------------------------------------------------------------------------

/// Performs Delaunay triangulation on a set of 2D points using the Bowyer-Watson
/// incremental algorithm. Returns a list of Triangle structs referencing indices
/// into the original points array. Caller owns the returned slice.
pub fn delaunayTriangulation(points: []const Point2D, allocator: Allocator) ![]Triangle {
    const n = points.len;
    if (n < 3) return try allocator.alloc(Triangle, 0);

    // Find bounding box and create super-triangle
    var min_x: f64 = points[0].x;
    var max_x: f64 = points[0].x;
    var min_y: f64 = points[0].y;
    var max_y: f64 = points[0].y;
    for (1..n) |i| {
        if (points[i].x < min_x) min_x = points[i].x;
        if (points[i].x > max_x) max_x = points[i].x;
        if (points[i].y < min_y) min_y = points[i].y;
        if (points[i].y > max_y) max_y = points[i].y;
    }
    const dx = max_x - min_x;
    const dy = max_y - min_y;
    const delta = @max(dx, dy);
    const mid_x = (min_x + max_x) / 2.0;
    const mid_y = (min_y + max_y) / 2.0;

    // Super-triangle vertices stored at indices n, n+1, n+2 in an extended array
    var all_points = try allocator.alloc(Point2D, n + 3);
    defer allocator.free(all_points);
    @memcpy(all_points[0..n], points);
    all_points[n] = Point2D{ .x = mid_x - 20.0 * delta, .y = mid_y - delta };
    all_points[n + 1] = Point2D{ .x = mid_x, .y = mid_y + 20.0 * delta };
    all_points[n + 2] = Point2D{ .x = mid_x + 20.0 * delta, .y = mid_y - delta };

    // Use ArrayLists for dynamic triangle storage
    var triangles = std.ArrayList(Triangle).init(allocator);
    defer triangles.deinit();
    try triangles.append(Triangle{ .a = n, .b = n + 1, .c = n + 2 });

    // Edge representation for polygon hole
    const Edge = struct { a: usize, b: usize };

    // Insert each point
    for (0..n) |pi| {
        var bad_triangles = std.ArrayList(usize).init(allocator);
        defer bad_triangles.deinit();

        // Find all triangles whose circumcircle contains the new point
        for (0..triangles.items.len) |ti| {
            const tri = triangles.items[ti];
            const cc = circumcircle(all_points[tri.a], all_points[tri.b], all_points[tri.c]);
            if (cc) |circle| {
                const dist = distance2D(circle.center, all_points[pi]);
                if (dist < circle.radius + 1e-10) {
                    try bad_triangles.append(ti);
                }
            }
        }

        // Find boundary polygon of the hole
        var polygon_edges = std.ArrayList(Edge).init(allocator);
        defer polygon_edges.deinit();

        for (bad_triangles.items) |bi| {
            const tri = triangles.items[bi];
            const edges = [3]Edge{
                Edge{ .a = tri.a, .b = tri.b },
                Edge{ .a = tri.b, .b = tri.c },
                Edge{ .a = tri.c, .b = tri.a },
            };
            for (edges) |edge| {
                var shared = false;
                for (bad_triangles.items) |bj| {
                    if (bi == bj) continue;
                    const other = triangles.items[bj];
                    const other_edges = [3]Edge{
                        Edge{ .a = other.a, .b = other.b },
                        Edge{ .a = other.b, .b = other.c },
                        Edge{ .a = other.c, .b = other.a },
                    };
                    for (other_edges) |oe| {
                        if ((edge.a == oe.a and edge.b == oe.b) or
                            (edge.a == oe.b and edge.b == oe.a))
                        {
                            shared = true;
                            break;
                        }
                    }
                    if (shared) break;
                }
                if (!shared) {
                    try polygon_edges.append(edge);
                }
            }
        }

        // Remove bad triangles (in reverse order to preserve indices)
        sort.block(usize, bad_triangles.items, {}, struct {
            fn f(_: void, a: usize, b: usize) bool {
                return a > b;
            }
        }.f);
        for (bad_triangles.items) |bi| {
            _ = triangles.orderedRemove(bi);
        }

        // Create new triangles from polygon edges to the new point
        for (polygon_edges.items) |edge| {
            try triangles.append(Triangle{ .a = edge.a, .b = edge.b, .c = pi });
        }
    }

    // Remove triangles that reference super-triangle vertices
    var result = std.ArrayList(Triangle).init(allocator);
    defer result.deinit();
    for (triangles.items) |tri| {
        if (tri.a >= n or tri.b >= n or tri.c >= n) continue;
        try result.append(tri);
    }

    const out = try allocator.alloc(Triangle, result.items.len);
    @memcpy(out, result.items);
    return out;
}

// ===========================================================================
// Tests
// ===========================================================================

test "Convex hull of a square" {
    const allocator = testing.allocator;
    const points = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 1, .y = 1 },
        .{ .x = 0, .y = 1 },
        .{ .x = 0.5, .y = 0.5 }, // interior point
    };
    const hull = try convexHull(&points, allocator);
    defer allocator.free(hull);

    // Hull of a square with an interior point should have 4 vertices
    try testing.expectEqual(@as(usize, 4), hull.len);
}

test "Convex hull of collinear points" {
    const allocator = testing.allocator;
    const points = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 1 },
        .{ .x = 2, .y = 2 },
    };
    const hull = try convexHull(&points, allocator);
    defer allocator.free(hull);

    // Collinear points: hull should have 2 endpoints
    try testing.expectEqual(@as(usize, 2), hull.len);
}

test "Polygon area of a unit square" {
    const square = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 1, .y = 1 },
        .{ .x = 0, .y = 1 },
    };
    const area = polygonArea(&square);
    try testing.expectApproxEqAbs(area, 1.0, 1e-10);
}

test "Polygon area of a triangle" {
    const tri = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 4, .y = 0 },
        .{ .x = 0, .y = 3 },
    };
    const area = polygonArea(&tri);
    try testing.expectApproxEqAbs(area, 6.0, 1e-10);
}

test "Point in polygon" {
    const square = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 4, .y = 0 },
        .{ .x = 4, .y = 4 },
        .{ .x = 0, .y = 4 },
    };
    try testing.expect(pointInPolygon(.{ .x = 2, .y = 2 }, &square));
    try testing.expect(!pointInPolygon(.{ .x = 5, .y = 5 }, &square));
    try testing.expect(!pointInPolygon(.{ .x = -1, .y = 2 }, &square));
}

test "Segment intersection" {
    // Crossing segments
    try testing.expect(segmentIntersect(
        .{ .x = 0, .y = 0 },
        .{ .x = 2, .y = 2 },
        .{ .x = 0, .y = 2 },
        .{ .x = 2, .y = 0 },
    ));
    // Non-crossing segments
    try testing.expect(!segmentIntersect(
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 0, .y = 1 },
        .{ .x = 1, .y = 1 },
    ));
    // Collinear overlapping
    try testing.expect(segmentIntersect(
        .{ .x = 0, .y = 0 },
        .{ .x = 2, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 3, .y = 0 },
    ));
}

test "Triangle area" {
    const area = triangleArea(
        .{ .x = 0, .y = 0 },
        .{ .x = 4, .y = 0 },
        .{ .x = 0, .y = 3 },
    );
    try testing.expectApproxEqAbs(area, 6.0, 1e-10);
}

test "Circumcircle" {
    // Right triangle at origin: (0,0), (1,0), (0,1)
    // Circumcenter should be at (0.5, 0.5), radius = sqrt(0.5)
    const cc = circumcircle(
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 0, .y = 1 },
    );
    try testing.expect(cc != null);
    if (cc) |circle| {
        try testing.expectApproxEqAbs(circle.center.x, 0.5, 1e-10);
        try testing.expectApproxEqAbs(circle.center.y, 0.5, 1e-10);
        try testing.expectApproxEqAbs(circle.radius, @sqrt(0.5), 1e-10);
    }
}

test "Line intersection" {
    // y = x and y = -x + 2 => intersection at (1, 1)
    const result = lineIntersection(
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 1 },
        .{ .x = 0, .y = 2 },
        .{ .x = 1, .y = -1 },
    );
    try testing.expect(result != null);
    if (result) |pt| {
        try testing.expectApproxEqAbs(pt.x, 1.0, 1e-10);
        try testing.expectApproxEqAbs(pt.y, 1.0, 1e-10);
    }

    // Parallel lines
    const parallel = lineIntersection(
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 1 },
        .{ .x = 0, .y = 1 },
        .{ .x = 1, .y = 1 },
    );
    try testing.expect(parallel == null);
}

test "Closest pair of points" {
    const allocator = testing.allocator;
    const points = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 3, .y = 4 },
        .{ .x = 1, .y = 0 },
        .{ .x = 10, .y = 10 },
        .{ .x = 1.5, .y = 0 },
    };
    const d = try closestPairOfPoints(&points, allocator);
    // Closest pair is (1,0) and (1.5,0) => distance = 0.5
    try testing.expectApproxEqAbs(d, 0.5, 1e-10);
}

test "Delaunay triangulation basic" {
    const allocator = testing.allocator;
    const points = [_]Point2D{
        .{ .x = 0, .y = 0 },
        .{ .x = 1, .y = 0 },
        .{ .x = 0.5, .y = 1 },
        .{ .x = 0.5, .y = 0.3 },
    };
    const tris = try delaunayTriangulation(&points, allocator);
    defer allocator.free(tris);

    // 4 points in general position should produce at least 2 triangles
    try testing.expect(tris.len >= 2);

    // Verify all triangle indices are valid
    for (tris) |tri| {
        try testing.expect(tri.a < points.len);
        try testing.expect(tri.b < points.len);
        try testing.expect(tri.c < points.len);
    }
}
