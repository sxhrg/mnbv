//! HaLa Memory Management — Aligned allocation, memory pools, and arenas.
//!
//! All allocations are 64-byte aligned for SIMD. Provides pool allocator
//! for high-frequency small allocations (e.g., temporary arrays in loops).

const std = @import("std");

pub const ALIGNMENT = 64;

/// Allocation statistics (global, atomic).
pub const AllocStats = struct {
    alloc_count: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    free_count: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    bytes_allocated: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    peak_bytes: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),

    pub fn recordAlloc(self: *AllocStats, size: usize) void {
        _ = self.alloc_count.fetchAdd(1, .monotonic);
        const new = self.bytes_allocated.fetchAdd(@intCast(size), .monotonic) + size;
        // Update peak (relaxed CAS loop)
        var peak = self.peak_bytes.load(.monotonic);
        while (new > peak) {
            const result = self.peak_bytes.cmpxchgWeak(peak, @intCast(new), .monotonic, .monotonic);
            if (result) |old| {
                peak = old;
            } else break;
        }
    }

    pub fn recordFree(self: *AllocStats, size: usize) void {
        _ = self.free_count.fetchAdd(1, .monotonic);
        _ = self.bytes_allocated.fetchSub(@intCast(size), .monotonic);
    }
};

pub var global_stats = AllocStats{};

/// Allocate aligned memory. Returns null on failure.
pub fn alignedAlloc(size: usize) ?[*]u8 {
    if (size == 0) return null;
    const mem = std.heap.page_allocator.alignedAlloc(u8, ALIGNMENT, size) catch return null;
    global_stats.recordAlloc(size);
    @memset(mem, 0);
    return mem.ptr;
}

/// Allocate aligned memory without zeroing.
pub fn alignedAllocUninit(size: usize) ?[*]u8 {
    if (size == 0) return null;
    const mem = std.heap.page_allocator.alignedAlloc(u8, ALIGNMENT, size) catch return null;
    global_stats.recordAlloc(size);
    return mem.ptr;
}

/// Free aligned memory.
pub fn alignedFree(ptr: [*]u8, size: usize) void {
    const slice: [*]align(ALIGNMENT) u8 = @alignCast(ptr);
    std.heap.page_allocator.free(slice[0..size]);
    global_stats.recordFree(size);
}

/// Arena allocator — bump allocation with bulk free.
/// Ideal for temporary computations within a single function scope.
pub const Arena = struct {
    blocks: std.ArrayList(Block),
    current: ?*Block = null,
    default_block_size: usize,

    const Block = struct {
        data: [*]align(ALIGNMENT) u8,
        size: usize,
        used: usize,
    };

    pub fn init(allocator: std.mem.Allocator, block_size: usize) Arena {
        return .{
            .blocks = std.ArrayList(Block).init(allocator),
            .default_block_size = block_size,
        };
    }

    pub fn deinit(self: *Arena) void {
        for (self.blocks.items) |block| {
            std.heap.page_allocator.free(block.data[0..block.size]);
        }
        self.blocks.deinit();
    }

    /// Allocate from the arena. Never fails (panics on OOM).
    pub fn alloc(self: *Arena, size: usize) [*]u8 {
        const aligned_size = (size + ALIGNMENT - 1) & ~(@as(usize, ALIGNMENT) - 1);

        if (self.current) |blk| {
            if (blk.used + aligned_size <= blk.size) {
                const ptr = blk.data + blk.used;
                blk.used += aligned_size;
                return ptr;
            }
        }

        // Need new block
        const block_size = @max(self.default_block_size, aligned_size);
        const mem = std.heap.page_allocator.alignedAlloc(u8, ALIGNMENT, block_size) catch @panic("OOM");
        const block = self.blocks.addOne() catch @panic("OOM");
        block.* = .{ .data = mem.ptr, .size = block_size, .used = aligned_size };
        self.current = block;
        return mem.ptr;
    }

    /// Reset arena (free all allocations but keep blocks for reuse).
    pub fn reset(self: *Arena) void {
        for (self.blocks.items) |*block| {
            block.used = 0;
        }
        if (self.blocks.items.len > 0) {
            self.current = &self.blocks.items[0];
        } else {
            self.current = null;
        }
    }

    /// Total bytes allocated by this arena.
    pub fn totalAllocated(self: *const Arena) usize {
        var total: usize = 0;
        for (self.blocks.items) |block| {
            total += block.size;
        }
        return total;
    }
};

// ═══════════════════════════════════════════════════════════════
//  C-ABI exports (for interop with C core)
// ═══════════════════════════════════════════════════════════════

export fn hala_zig_alloc(size: usize) callconv(.C) ?*anyopaque {
    return @ptrCast(alignedAlloc(size));
}

export fn hala_zig_free(ptr: ?*anyopaque, size: usize) callconv(.C) void {
    if (ptr) |p| {
        alignedFree(@ptrCast(p), size);
    }
}

export fn hala_zig_alloc_stats(out_alloc: *u64, out_free: *u64, out_bytes: *u64, out_peak: *u64) callconv(.C) void {
    out_alloc.* = global_stats.alloc_count.load(.monotonic);
    out_free.* = global_stats.free_count.load(.monotonic);
    out_bytes.* = global_stats.bytes_allocated.load(.monotonic);
    out_peak.* = global_stats.peak_bytes.load(.monotonic);
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "aligned_alloc_free" {
    const ptr = alignedAlloc(1024) orelse return error.SkipZigTest;
    // Check alignment
    try std.testing.expect(@intFromPtr(ptr) % ALIGNMENT == 0);
    // Check zeroed
    try std.testing.expectEqual(@as(u8, 0), ptr[0]);
    try std.testing.expectEqual(@as(u8, 0), ptr[1023]);
    alignedFree(ptr, 1024);
}

test "arena_basic" {
    var arena = Arena.init(std.testing.allocator, 4096);
    defer arena.deinit();

    const p1 = arena.alloc(128);
    const p2 = arena.alloc(256);
    try std.testing.expect(@intFromPtr(p1) != @intFromPtr(p2));
    try std.testing.expect(arena.totalAllocated() >= 384);

    arena.reset();
    const p3 = arena.alloc(64);
    // After reset, should reuse same block
    try std.testing.expect(@intFromPtr(p3) == @intFromPtr(p1));
}
