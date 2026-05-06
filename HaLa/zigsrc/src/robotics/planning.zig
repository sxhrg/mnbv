const std = @import("std");
const math = std.math;
const testing = std.testing;
const Allocator = std.mem.Allocator;

// ============================================================================
// RRT - Rapidly-exploring Random Tree
// ============================================================================

pub const RRTNode = struct {
    x: f64,
    y: f64,
    parent_idx: ?usize,
};

pub const CircleObstacle = struct {
    cx: f64,
    cy: f64,
    radius: f64,
};

pub const RRT = struct {
    nodes: std.ArrayList(RRTNode),
    x_min: f64,
    x_max: f64,
    y_min: f64,
    y_max: f64,
    step_size: f64,
    goal_threshold: f64,
    max_iterations: usize,
    obstacles: []const CircleObstacle,
    rng: std.Random,

    pub fn init(
        allocator: Allocator,
        x_min: f64,
        x_max: f64,
        y_min: f64,
        y_max: f64,
        step_size: f64,
        goal_threshold: f64,
        max_iterations: usize,
        obstacles: []const CircleObstacle,
        seed: u64,
    ) RRT {
        var pcg = std.Random.DefaultPrng.init(seed);
        return RRT{
            .nodes = std.ArrayList(RRTNode).init(allocator),
            .x_min = x_min,
            .x_max = x_max,
            .y_min = y_min,
            .y_max = y_max,
            .step_size = step_size,
            .goal_threshold = goal_threshold,
            .max_iterations = max_iterations,
            .obstacles = obstacles,
            .rng = pcg.random(),
        };
    }

    pub fn deinit(self: *RRT) void {
        self.nodes.deinit();
    }

    pub fn randomSample(self: *RRT) [2]f64 {
        const x = self.x_min + self.rng.float(f64) * (self.x_max - self.x_min);
        const y = self.y_min + self.rng.float(f64) * (self.y_max - self.y_min);
        return .{ x, y };
    }

    pub fn nearestNode(self: *const RRT, point: [2]f64) usize {
        var min_dist: f64 = math.inf(f64);
        var nearest_idx: usize = 0;
        for (self.nodes.items, 0..) |node, i| {
            const dx = node.x - point[0];
            const dy = node.y - point[1];
            const dist = @sqrt(dx * dx + dy * dy);
            if (dist < min_dist) {
                min_dist = dist;
                nearest_idx = i;
            }
        }
        return nearest_idx;
    }

    pub fn steer(self: *const RRT, from: RRTNode, toward: [2]f64) [2]f64 {
        const dx = toward[0] - from.x;
        const dy = toward[1] - from.y;
        const dist = @sqrt(dx * dx + dy * dy);
        if (dist <= self.step_size) {
            return toward;
        }
        const ratio = self.step_size / dist;
        return .{ from.x + dx * ratio, from.y + dy * ratio };
    }

    pub fn isCollisionFree(self: *const RRT, x1: f64, y1: f64, x2: f64, y2: f64) bool {
        const n_checks: usize = 20;
        for (0..n_checks + 1) |i| {
            const t: f64 = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n_checks));
            const px = x1 + t * (x2 - x1);
            const py = y1 + t * (y2 - y1);
            for (self.obstacles) |obs| {
                const dx = px - obs.cx;
                const dy = py - obs.cy;
                if (@sqrt(dx * dx + dy * dy) <= obs.radius) {
                    return false;
                }
            }
        }
        return true;
    }

    pub fn buildRRT(self: *RRT, start: [2]f64, goal: [2]f64) !?std.ArrayList([2]f64) {
        try self.nodes.append(RRTNode{ .x = start[0], .y = start[1], .parent_idx = null });

        for (0..self.max_iterations) |_| {
            const sample = self.randomSample();
            const nearest_idx = self.nearestNode(sample);
            const nearest = self.nodes.items[nearest_idx];
            const new_point = self.steer(nearest, sample);

            if (self.isCollisionFree(nearest.x, nearest.y, new_point[0], new_point[1])) {
                try self.nodes.append(RRTNode{
                    .x = new_point[0],
                    .y = new_point[1],
                    .parent_idx = nearest_idx,
                });

                const dx = new_point[0] - goal[0];
                const dy = new_point[1] - goal[1];
                if (@sqrt(dx * dx + dy * dy) <= self.goal_threshold) {
                    const goal_idx = self.nodes.items.len - 1;
                    return try self.extractPath(goal_idx);
                }
            }
        }
        return null;
    }

    pub fn extractPath(self: *const RRT, goal_idx: usize) !std.ArrayList([2]f64) {
        var path = std.ArrayList([2]f64).init(self.nodes.allocator);
        var current: ?usize = goal_idx;
        while (current) |idx| {
            const node = self.nodes.items[idx];
            try path.append(.{ node.x, node.y });
            current = node.parent_idx;
        }
        // Reverse the path so it goes from start to goal
        var left: usize = 0;
        var right: usize = path.items.len - 1;
        while (left < right) {
            const tmp = path.items[left];
            path.items[left] = path.items[right];
            path.items[right] = tmp;
            left += 1;
            right -= 1;
        }
        return path;
    }
};


// ============================================================================
// A* Path Planning on a Grid
// ============================================================================

pub const GridCell = struct {
    row: usize,
    col: usize,
};

pub const GridNode = struct {
    row: usize,
    col: usize,
    g_cost: f64,
    h_cost: f64,
    f_cost: f64,
    parent: ?GridCell,
};

pub const AStar = struct {
    rows: usize,
    cols: usize,
    occupancy: []const bool, // true = obstacle
    eight_connected: bool,

    pub fn init(rows: usize, cols: usize, occupancy: []const bool, eight_connected: bool) AStar {
        return AStar{
            .rows = rows,
            .cols = cols,
            .occupancy = occupancy,
            .eight_connected = eight_connected,
        };
    }

    pub fn heuristic(self: *const AStar, r1: usize, c1: usize, r2: usize, c2: usize) f64 {
        if (self.eight_connected) {
            // Euclidean distance for 8-connected
            const dr: f64 = @as(f64, @floatFromInt(r1)) - @as(f64, @floatFromInt(r2));
            const dc: f64 = @as(f64, @floatFromInt(c1)) - @as(f64, @floatFromInt(c2));
            return @sqrt(dr * dr + dc * dc);
        } else {
            // Manhattan distance for 4-connected
            const dr = if (r1 > r2) r1 - r2 else r2 - r1;
            const dc = if (c1 > c2) c1 - c2 else c2 - c1;
            return @as(f64, @floatFromInt(dr + dc));
        }
    }

    const Neighbor = struct {
        row: usize,
        col: usize,
        cost: f64,
    };

    pub fn getNeighbors(self: *const AStar, row: usize, col: usize, buffer: []Neighbor) usize {
        var count: usize = 0;
        const offsets_4 = [_][2]i32{ .{ -1, 0 }, .{ 1, 0 }, .{ 0, -1 }, .{ 0, 1 } };
        const offsets_8 = [_][2]i32{
            .{ -1, 0 },  .{ 1, 0 },  .{ 0, -1 }, .{ 0, 1 },
            .{ -1, -1 }, .{ -1, 1 }, .{ 1, -1 },  .{ 1, 1 },
        };
        const offsets: []const [2]i32 = if (self.eight_connected) &offsets_8 else &offsets_4;

        for (offsets) |off| {
            const nr_i: i64 = @as(i64, @intCast(row)) + off[0];
            const nc_i: i64 = @as(i64, @intCast(col)) + off[1];
            if (nr_i < 0 or nc_i < 0) continue;
            const nr: usize = @intCast(nr_i);
            const nc: usize = @intCast(nc_i);
            if (nr >= self.rows or nc >= self.cols) continue;
            if (self.occupancy[nr * self.cols + nc]) continue;

            const cost: f64 = if (off[0] != 0 and off[1] != 0) @sqrt(2.0) else 1.0;
            if (count < buffer.len) {
                buffer[count] = Neighbor{ .row = nr, .col = nc, .cost = cost };
                count += 1;
            }
        }
        return count;
    }

    pub fn findPath(self: *const AStar, allocator: Allocator, start: GridCell, goal: GridCell) !?std.ArrayList(GridCell) {
        const total = self.rows * self.cols;
        var g_costs = try allocator.alloc(f64, total);
        defer allocator.free(g_costs);
        var visited = try allocator.alloc(bool, total);
        defer allocator.free(visited);
        var parents = try allocator.alloc(?GridCell, total);
        defer allocator.free(parents);

        for (0..total) |i| {
            g_costs[i] = math.inf(f64);
            visited[i] = false;
            parents[i] = null;
        }

        const start_idx = start.row * self.cols + start.col;
        g_costs[start_idx] = 0.0;

        // Simple priority queue using ArrayList (sorted insertion)
        var open_list = std.ArrayList(GridNode).init(allocator);
        defer open_list.deinit();

        const h = self.heuristic(start.row, start.col, goal.row, goal.col);
        try open_list.append(GridNode{
            .row = start.row,
            .col = start.col,
            .g_cost = 0.0,
            .h_cost = h,
            .f_cost = h,
            .parent = null,
        });

        while (open_list.items.len > 0) {
            // Find node with minimum f_cost
            var min_idx: usize = 0;
            for (open_list.items, 0..) |node, i| {
                if (node.f_cost < open_list.items[min_idx].f_cost) {
                    min_idx = i;
                }
            }
            const current = open_list.orderedRemove(min_idx);
            const curr_idx = current.row * self.cols + current.col;

            if (visited[curr_idx]) continue;
            visited[curr_idx] = true;

            if (current.row == goal.row and current.col == goal.col) {
                return self.reconstructPath(allocator, parents, start, goal);
            }

            var neighbor_buf: [8]Neighbor = undefined;
            const n_neighbors = self.getNeighbors(current.row, current.col, &neighbor_buf);

            for (0..n_neighbors) |i| {
                const nb = neighbor_buf[i];
                const nb_idx = nb.row * self.cols + nb.col;
                if (visited[nb_idx]) continue;

                const tentative_g = current.g_cost + nb.cost;
                if (tentative_g < g_costs[nb_idx]) {
                    g_costs[nb_idx] = tentative_g;
                    parents[nb_idx] = GridCell{ .row = current.row, .col = current.col };
                    const nb_h = self.heuristic(nb.row, nb.col, goal.row, goal.col);
                    try open_list.append(GridNode{
                        .row = nb.row,
                        .col = nb.col,
                        .g_cost = tentative_g,
                        .h_cost = nb_h,
                        .f_cost = tentative_g + nb_h,
                        .parent = GridCell{ .row = current.row, .col = current.col },
                    });
                }
            }
        }
        return null;
    }

    pub fn reconstructPath(self: *const AStar, allocator: Allocator, parents: []const ?GridCell, start: GridCell, goal: GridCell) !std.ArrayList(GridCell) {
        var path = std.ArrayList(GridCell).init(allocator);
        var current: ?GridCell = goal;
        while (current) |cell| {
            try path.append(cell);
            if (cell.row == start.row and cell.col == start.col) break;
            const idx = cell.row * self.cols + cell.col;
            current = parents[idx];
        }
        // Reverse path
        var left: usize = 0;
        var right: usize = if (path.items.len > 0) path.items.len - 1 else 0;
        while (left < right) {
            const tmp = path.items[left];
            path.items[left] = path.items[right];
            path.items[right] = tmp;
            left += 1;
            right -= 1;
        }
        return path;
    }
};

// ============================================================================
// Trajectory Planning - Cubic Spline Interpolation
// ============================================================================

pub const CubicSpline = struct {
    t: []const f64,
    x: []const f64,
    a: []f64,
    b: []f64,
    c: []f64,
    d: []f64,
    n: usize,
    allocator: Allocator,

    pub fn init(allocator: Allocator, t: []const f64, x: []const f64) !CubicSpline {
        const n = t.len - 1;
        var a = try allocator.alloc(f64, n);
        var b = try allocator.alloc(f64, n);
        var c = try allocator.alloc(f64, n + 1);
        var d = try allocator.alloc(f64, n);

        // Copy x values to a
        for (0..n) |i| {
            a[i] = x[i];
        }

        // Compute h
        var h = try allocator.alloc(f64, n);
        defer allocator.free(h);
        for (0..n) |i| {
            h[i] = t[i + 1] - t[i];
        }

        // Solve tridiagonal system for c
        var alpha = try allocator.alloc(f64, n);
        defer allocator.free(alpha);
        for (1..n) |i| {
            alpha[i] = (3.0 / h[i]) * (x[i + 1] - x[i]) - (3.0 / h[i - 1]) * (x[i] - x[i - 1]);
        }

        var l = try allocator.alloc(f64, n + 1);
        defer allocator.free(l);
        var mu = try allocator.alloc(f64, n + 1);
        defer allocator.free(mu);
        var z = try allocator.alloc(f64, n + 1);
        defer allocator.free(z);

        l[0] = 1.0;
        mu[0] = 0.0;
        z[0] = 0.0;

        for (1..n) |i| {
            l[i] = 2.0 * (t[i + 1] - t[i - 1]) - h[i - 1] * mu[i - 1];
            mu[i] = h[i] / l[i];
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
        }

        l[n] = 1.0;
        z[n] = 0.0;
        c[n] = 0.0;

        var j: usize = n;
        while (j > 0) {
            j -= 1;
            c[j] = z[j] - mu[j] * c[j + 1];
            b[j] = (x[j + 1] - x[j]) / h[j] - h[j] * (c[j + 1] + 2.0 * c[j]) / 3.0;
            d[j] = (c[j + 1] - c[j]) / (3.0 * h[j]);
        }

        return CubicSpline{
            .t = t,
            .x = x,
            .a = a,
            .b = b,
            .c = c,
            .d = d,
            .n = n,
            .allocator = allocator,
        };
    }

    pub fn deinit(self: *CubicSpline) void {
        self.allocator.free(self.a);
        self.allocator.free(self.b);
        self.allocator.free(self.c);
        self.allocator.free(self.d);
    }

    pub fn evaluate(self: *const CubicSpline, t_val: f64) f64 {
        // Find the right interval
        var i: usize = 0;
        for (0..self.n) |idx| {
            if (t_val >= self.t[idx] and t_val <= self.t[idx + 1]) {
                i = idx;
                break;
            }
        }
        const dt = t_val - self.t[i];
        return self.a[i] + self.b[i] * dt + self.c[i] * dt * dt + self.d[i] * dt * dt * dt;
    }
};

// ============================================================================
// Tests
// ============================================================================

test "RRT basic initialization" {
    const allocator = testing.allocator;
    const obstacles = [_]CircleObstacle{
        .{ .cx = 5.0, .cy = 5.0, .radius = 1.0 },
    };
    var rrt = RRT.init(allocator, 0.0, 10.0, 0.0, 10.0, 0.5, 0.5, 1000, &obstacles, 42);
    defer rrt.deinit();

    try testing.expectEqual(rrt.nodes.items.len, 0);
    try testing.expectEqual(rrt.step_size, 0.5);
}

test "RRT collision detection" {
    const allocator = testing.allocator;
    const obstacles = [_]CircleObstacle{
        .{ .cx = 5.0, .cy = 5.0, .radius = 1.0 },
    };
    var rrt = RRT.init(allocator, 0.0, 10.0, 0.0, 10.0, 0.5, 0.5, 1000, &obstacles, 42);
    defer rrt.deinit();

    // Path that goes through obstacle
    try testing.expect(!rrt.isCollisionFree(4.0, 5.0, 6.0, 5.0));
    // Path that avoids obstacle
    try testing.expect(rrt.isCollisionFree(0.0, 0.0, 1.0, 1.0));
}

test "CubicSpline interpolation" {
    const allocator = testing.allocator;
    const t = [_]f64{ 0.0, 1.0, 2.0, 3.0 };
    const x = [_]f64{ 0.0, 1.0, 0.0, 1.0 };

    var spline = try CubicSpline.init(allocator, &t, &x);
    defer spline.deinit();

    // Spline should pass through the data points
    const eps = 1e-10;
    try testing.expectApproxEqAbs(spline.evaluate(0.0), 0.0, eps);
    try testing.expectApproxEqAbs(spline.evaluate(1.0), 1.0, eps);
    try testing.expectApproxEqAbs(spline.evaluate(2.0), 0.0, eps);
}
