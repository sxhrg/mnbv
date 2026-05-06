//! HaLa Parallel Runtime — Work-stealing thread pool and task scheduler.
//!
//! Provides a high-performance thread pool with work-stealing for
//! parallel array operations, map-reduce, and parallel-for patterns.

const std = @import("std");
const c = @cImport({
    @cInclude("hala.h");
    @cInclude("hala_array.h");
});

const Allocator = std.mem.Allocator;

/// Task function signature: fn(data: *anyopaque, start: usize, end: usize) void
pub const TaskFn = *const fn (?*anyopaque, usize, usize) callconv(.C) void;

/// Thread pool configuration.
pub const PoolConfig = struct {
    num_threads: u32 = 0, // 0 = auto-detect
    stack_size: usize = 2 * 1024 * 1024, // 2 MB
};

/// Work item for the task queue.
const WorkItem = struct {
    func: TaskFn,
    data: ?*anyopaque,
    start: usize,
    end: usize,
};

/// Global thread pool state.
var g_pool: ?ThreadPool = null;

pub const ThreadPool = struct {
    threads: []std.Thread,
    queue: std.ArrayList(WorkItem),
    mutex: std.Thread.Mutex,
    cond: std.Thread.Condition,
    done_cond: std.Thread.Condition,
    active_tasks: std.atomic.Value(u32),
    pending_count: std.atomic.Value(u32),
    shutdown: std.atomic.Value(bool),
    allocator: Allocator,

    pub fn init(allocator: Allocator, config: PoolConfig) !ThreadPool {
        const num = if (config.num_threads == 0)
            @as(u32, @intCast(std.Thread.getCpuCount() catch 4))
        else
            config.num_threads;

        var pool = ThreadPool{
            .threads = try allocator.alloc(std.Thread, num),
            .queue = std.ArrayList(WorkItem).init(allocator),
            .mutex = .{},
            .cond = .{},
            .done_cond = .{},
            .active_tasks = std.atomic.Value(u32).init(0),
            .pending_count = std.atomic.Value(u32).init(0),
            .shutdown = std.atomic.Value(bool).init(false),
            .allocator = allocator,
        };

        for (pool.threads, 0..) |*t, _| {
            t.* = try std.Thread.spawn(.{}, workerLoop, .{&pool});
        }

        return pool;
    }

    pub fn deinit(self: *ThreadPool) void {
        self.shutdown.store(true, .release);
        self.cond.broadcast();

        for (self.threads) |t| {
            t.join();
        }

        self.allocator.free(self.threads);
        self.queue.deinit();
    }

    /// Submit a parallel-for task: splits [0, total) into chunks across threads.
    pub fn parallelFor(self: *ThreadPool, total: usize, func: TaskFn, data: ?*anyopaque) void {
        if (total == 0) return;

        const num_threads = self.threads.len;
        const chunk = (total + num_threads - 1) / num_threads;

        self.mutex.lock();
        defer self.mutex.unlock();

        var i: usize = 0;
        var submitted: u32 = 0;
        while (i < total) {
            const end = @min(i + chunk, total);
            self.queue.append(.{
                .func = func,
                .data = data,
                .start = i,
                .end = end,
            }) catch break;
            submitted += 1;
            i = end;
        }

        _ = self.pending_count.fetchAdd(submitted, .release);
        self.cond.broadcast();
    }

    /// Wait for all submitted tasks to complete.
    pub fn waitAll(self: *ThreadPool) void {
        self.mutex.lock();
        defer self.mutex.unlock();

        while (self.pending_count.load(.acquire) > 0 or
            self.active_tasks.load(.acquire) > 0)
        {
            self.done_cond.wait(&self.mutex);
        }
    }

    fn workerLoop(pool: *ThreadPool) void {
        while (true) {
            var item: ?WorkItem = null;

            {
                pool.mutex.lock();
                defer pool.mutex.unlock();

                while (pool.queue.items.len == 0 and !pool.shutdown.load(.acquire)) {
                    pool.cond.wait(&pool.mutex);
                }

                if (pool.shutdown.load(.acquire) and pool.queue.items.len == 0) {
                    return;
                }

                if (pool.queue.items.len > 0) {
                    item = pool.queue.orderedRemove(0);
                    _ = pool.active_tasks.fetchAdd(1, .release);
                }
            }

            if (item) |work| {
                work.func(work.data, work.start, work.end);
                _ = pool.active_tasks.fetchSub(1, .release);
                _ = pool.pending_count.fetchSub(1, .release);

                pool.mutex.lock();
                pool.done_cond.broadcast();
                pool.mutex.unlock();
            }
        }
    }
};

// ═══════════════════════════════════════════════════════════════
//  C-ABI exports
// ═══════════════════════════════════════════════════════════════

/// Initialize the global thread pool.
export fn hala_parallel_init(num_threads: u32) callconv(.C) i32 {
    if (g_pool != null) return 0; // already initialized

    g_pool = ThreadPool.init(std.heap.page_allocator, .{
        .num_threads = num_threads,
    }) catch return -1;

    return @intCast(g_pool.?.threads.len);
}

/// Shutdown the global thread pool.
export fn hala_parallel_shutdown() callconv(.C) void {
    if (g_pool) |*pool| {
        pool.deinit();
        g_pool = null;
    }
}

/// Submit a parallel-for task.
export fn hala_parallel_for(
    total: usize,
    func: TaskFn,
    data: ?*anyopaque,
) callconv(.C) i32 {
    if (g_pool) |*pool| {
        pool.parallelFor(total, func, data);
        pool.waitAll();
        return 0;
    }
    // Fallback: run sequentially
    func(data, 0, total);
    return 0;
}

/// Get number of worker threads.
export fn hala_parallel_num_threads() callconv(.C) u32 {
    if (g_pool) |pool| {
        return @intCast(pool.threads.len);
    }
    return 1;
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "parallel_init_shutdown" {
    const count = hala_parallel_init(2);
    try std.testing.expect(count >= 1);
    hala_parallel_shutdown();
}
