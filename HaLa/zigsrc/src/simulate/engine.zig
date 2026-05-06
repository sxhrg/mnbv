const std = @import("std");
const math = std.math;
const testing = std.testing;

// ═══════════════════════════════════════════════════════════════════
// Discrete Event Simulation Engine
// ═══════════════════════════════════════════════════════════════════

pub const Event = struct {
    time: f64,
    event_type: u32,
    entity_id: u32,
    priority: u32,
};

pub const EventQueue = struct {
    events: [256]Event = undefined,
    count: usize = 0,

    pub fn push(self: *EventQueue, event: Event) void {
        if (self.count >= 256) return;
        self.events[self.count] = event;
        self.count += 1;
        // Bubble up (min-heap by time)
        var i = self.count - 1;
        while (i > 0) {
            const parent = (i - 1) / 2;
            if (self.events[i].time < self.events[parent].time) {
                const tmp = self.events[i];
                self.events[i] = self.events[parent];
                self.events[parent] = tmp;
                i = parent;
            } else break;
        }
    }

    pub fn pop(self: *EventQueue) ?Event {
        if (self.count == 0) return null;
        const result = self.events[0];
        self.count -= 1;
        if (self.count > 0) {
            self.events[0] = self.events[self.count];
            // Sift down
            var i: usize = 0;
            while (true) {
                var smallest = i;
                const left = 2 * i + 1;
                const right = 2 * i + 2;
                if (left < self.count and self.events[left].time < self.events[smallest].time) smallest = left;
                if (right < self.count and self.events[right].time < self.events[smallest].time) smallest = right;
                if (smallest == i) break;
                const tmp = self.events[i];
                self.events[i] = self.events[smallest];
                self.events[smallest] = tmp;
                i = smallest;
            }
        }
        return result;
    }

    pub fn isEmpty(self: *const EventQueue) bool {
        return self.count == 0;
    }
};

// ═══════════════════════════════════════════════════════════════════
// Continuous Simulation (ODE-based)
// ═══════════════════════════════════════════════════════════════════

pub fn eulerStep(state: []f64, deriv_fn: *const fn ([]const f64, f64) [16]f64, t: f64, dt: f64, dim: usize) void {
    const derivs = deriv_fn(state[0..dim], t);
    for (0..dim) |i| {
        state[i] += dt * derivs[i];
    }
}

pub fn rk4Step(state: []f64, deriv_fn: *const fn ([]const f64, f64) [16]f64, t: f64, dt: f64, dim: usize) void {
    var k1: [16]f64 = undefined;
    var k2: [16]f64 = undefined;
    var k3: [16]f64 = undefined;
    var k4: [16]f64 = undefined;
    var temp: [16]f64 = undefined;

    const d1 = deriv_fn(state[0..dim], t);
    for (0..dim) |i| k1[i] = d1[i];

    for (0..dim) |i| temp[i] = state[i] + 0.5 * dt * k1[i];
    const d2 = deriv_fn(temp[0..dim], t + 0.5 * dt);
    for (0..dim) |i| k2[i] = d2[i];

    for (0..dim) |i| temp[i] = state[i] + 0.5 * dt * k2[i];
    const d3 = deriv_fn(temp[0..dim], t + 0.5 * dt);
    for (0..dim) |i| k3[i] = d3[i];

    for (0..dim) |i| temp[i] = state[i] + dt * k3[i];
    const d4 = deriv_fn(temp[0..dim], t + dt);
    for (0..dim) |i| k4[i] = d4[i];

    for (0..dim) |i| {
        state[i] += dt / 6.0 * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
    }
}

// ═══════════════════════════════════════════════════════════════════
// Monte Carlo Simulation
// ═══════════════════════════════════════════════════════════════════

pub fn monteCarloIntegrate(
    f: *const fn ([]const f64) f64,
    lower: []const f64,
    upper: []const f64,
    dim: usize,
    n_samples: usize,
) f64 {
    var seed: u64 = 98765;
    const rand01 = struct {
        fn next(s: *u64) f64 {
            s.* = s.* *% 6364136223846793005 +% 1442695040888963407;
            return @as(f64, @floatFromInt(s.* >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
        }
    };

    var volume: f64 = 1.0;
    for (0..dim) |d| volume *= (upper[d] - lower[d]);

    var sum: f64 = 0;
    var point: [16]f64 = undefined;
    for (0..n_samples) |_| {
        for (0..dim) |d| {
            point[d] = lower[d] + rand01.next(&seed) * (upper[d] - lower[d]);
        }
        sum += f(point[0..dim]);
    }

    return volume * sum / @as(f64, @floatFromInt(n_samples));
}

// ═══════════════════════════════════════════════════════════════════
// Queuing System (M/M/1)
// ═══════════════════════════════════════════════════════════════════

pub const QueueStats = struct {
    avg_wait: f64,
    avg_queue_len: f64,
    utilization: f64,
    total_served: usize,
};

pub fn mm1Queue(arrival_rate: f64, service_rate: f64, max_events: usize) QueueStats {
    var eq = EventQueue{};
    var seed: u64 = 11111;
    const rand_exp = struct {
        fn next(s: *u64, rate: f64) f64 {
            s.* = s.* *% 6364136223846793005 +% 1442695040888963407;
            const u = @as(f64, @floatFromInt(s.* >> 33)) / @as(f64, @floatFromInt(@as(u64, 1) << 31));
            return -@log(@max(u, 1e-20)) / rate;
        }
    };

    // Schedule first arrival
    eq.push(.{ .time = rand_exp.next(&seed, arrival_rate), .event_type = 0, .entity_id = 0, .priority = 0 });

    var clock: f64 = 0;
    var queue_len: usize = 0;
    var server_busy = false;
    var total_wait: f64 = 0;
    var total_served: usize = 0;
    var total_queue_area: f64 = 0;
    var total_busy: f64 = 0;
    var events_processed: usize = 0;

    while (events_processed < max_events) {
        const maybe_event = eq.pop();
        if (maybe_event == null) break;
        const event = maybe_event.?;

        total_queue_area += @as(f64, @floatFromInt(queue_len)) * (event.time - clock);
        if (server_busy) total_busy += event.time - clock;
        clock = event.time;
        events_processed += 1;

        if (event.event_type == 0) { // Arrival
            // Schedule next arrival
            if (events_processed + 1 < max_events) {
                eq.push(.{ .time = clock + rand_exp.next(&seed, arrival_rate), .event_type = 0, .entity_id = 0, .priority = 0 });
            }
            if (!server_busy) {
                server_busy = true;
                eq.push(.{ .time = clock + rand_exp.next(&seed, service_rate), .event_type = 1, .entity_id = 0, .priority = 0 });
            } else {
                queue_len += 1;
            }
        } else { // Departure
            total_served += 1;
            if (queue_len > 0) {
                queue_len -= 1;
                total_wait += clock;
                eq.push(.{ .time = clock + rand_exp.next(&seed, service_rate), .event_type = 1, .entity_id = 0, .priority = 0 });
            } else {
                server_busy = false;
            }
        }
    }

    return .{
        .avg_wait = if (total_served > 0) total_wait / @as(f64, @floatFromInt(total_served)) else 0,
        .avg_queue_len = if (clock > 0) total_queue_area / clock else 0,
        .utilization = if (clock > 0) total_busy / clock else 0,
        .total_served = total_served,
    };
}

// ═══════════════════════════════════════════════════════════════════
// Agent-Based Model (simple)
// ═══════════════════════════════════════════════════════════════════

pub const Agent = struct {
    x: f64,
    y: f64,
    vx: f64,
    vy: f64,
    state: u8, // 0=susceptible, 1=infected, 2=recovered
};

pub fn updateAgents(agents: []Agent, n: usize, dt: f64, infection_radius: f64, recovery_rate: f64) void {
    // Move agents
    for (0..n) |i| {
        agents[i].x += agents[i].vx * dt;
        agents[i].y += agents[i].vy * dt;
        // Bounce off walls [0,100]
        if (agents[i].x < 0 or agents[i].x > 100) agents[i].vx = -agents[i].vx;
        if (agents[i].y < 0 or agents[i].y > 100) agents[i].vy = -agents[i].vy;
        agents[i].x = @max(0, @min(100, agents[i].x));
        agents[i].y = @max(0, @min(100, agents[i].y));
    }

    // Infection spread
    for (0..n) |i| {
        if (agents[i].state != 0) continue;
        for (0..n) |j| {
            if (agents[j].state != 1) continue;
            const dx = agents[i].x - agents[j].x;
            const dy = agents[i].y - agents[j].y;
            if (dx * dx + dy * dy < infection_radius * infection_radius) {
                agents[i].state = 1;
                break;
            }
        }
    }

    // Recovery
    for (0..n) |i| {
        if (agents[i].state == 1 and recovery_rate > 0.5) {
            agents[i].state = 2;
        }
    }
}

// ═══════════════════════════════════════════════════════════════════
// Tests
// ═══════════════════════════════════════════════════════════════════

test "event queue push/pop" {
    var eq = EventQueue{};
    eq.push(.{ .time = 3.0, .event_type = 0, .entity_id = 0, .priority = 0 });
    eq.push(.{ .time = 1.0, .event_type = 1, .entity_id = 0, .priority = 0 });
    eq.push(.{ .time = 2.0, .event_type = 2, .entity_id = 0, .priority = 0 });

    const e1 = eq.pop().?;
    try testing.expectApproxEqAbs(e1.time, 1.0, 1e-10);
    const e2 = eq.pop().?;
    try testing.expectApproxEqAbs(e2.time, 2.0, 1e-10);
    const e3 = eq.pop().?;
    try testing.expectApproxEqAbs(e3.time, 3.0, 1e-10);
    try testing.expect(eq.pop() == null);
}

fn harmonicOscillator(state: []const f64, _: f64) [16]f64 {
    var result: [16]f64 = [_]f64{0} ** 16;
    result[0] = state[1]; // dx/dt = v
    result[1] = -state[0]; // dv/dt = -x
    return result;
}

test "euler step" {
    var state = [_]f64{ 1.0, 0.0 }; // x=1, v=0
    eulerStep(&state, &harmonicOscillator, 0, 0.01, 2);
    try testing.expectApproxEqAbs(state[0], 1.0, 0.01);
    try testing.expect(state[1] < 0); // velocity should be negative
}

test "rk4 step energy conservation" {
    var state = [_]f64{ 1.0, 0.0 };
    const e0 = state[0] * state[0] + state[1] * state[1];
    for (0..1000) |i| {
        rk4Step(&state, &harmonicOscillator, @as(f64, @floatFromInt(i)) * 0.01, 0.01, 2);
    }
    const e1 = state[0] * state[0] + state[1] * state[1];
    try testing.expectApproxEqAbs(e0, e1, 1e-6);
}

fn unitSphere(x: []const f64) f64 {
    var r2: f64 = 0;
    for (x) |v| r2 += v * v;
    return if (r2 <= 1.0) 1.0 else 0.0;
}

test "monte carlo pi estimation" {
    const lower = [_]f64{ -1, -1 };
    const upper = [_]f64{ 1, 1 };
    const area = monteCarloIntegrate(&unitSphere, &lower, &upper, 2, 10000);
    try testing.expect(@abs(area - math.pi) < 0.2);
}

test "mm1 queue" {
    const stats = mm1Queue(0.5, 1.0, 500);
    try testing.expect(stats.total_served > 0);
    try testing.expect(stats.utilization > 0 and stats.utilization < 1);
}
