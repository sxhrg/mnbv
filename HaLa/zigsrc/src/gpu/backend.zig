//! HaLa GPU Backend — GPU compute abstraction layer.
//!
//! Provides a unified interface for GPU compute dispatch across
//! Vulkan, CUDA, and CPU fallback backends.

const std = @import("std");
const c = @cImport({
    @cInclude("hala.h");
    @cInclude("hala_array.h");
});

/// GPU backend type.
pub const BackendType = enum(u32) {
    cpu = 0,
    cuda = 1,
    vulkan = 2,
    metal = 3,
};

/// Device information.
pub const DeviceInfo = struct {
    name: [256]u8 = [_]u8{0} ** 256,
    total_memory: u64 = 0,
    compute_units: u32 = 0,
    backend: BackendType = .cpu,
    device_id: u32 = 0,
};

/// GPU memory allocation.
pub const DeviceBuffer = struct {
    ptr: ?*anyopaque = null,
    size: usize = 0,
    device_id: u32 = 0,
    backend: BackendType = .cpu,

    pub fn free(self: *DeviceBuffer) void {
        if (self.ptr) |p| {
            switch (self.backend) {
                .cpu => {
                    const aligned: [*]align(64) u8 = @alignCast(@ptrCast(p));
                    std.heap.page_allocator.free(aligned[0..self.size]);
                },
                else => {}, // GPU backends: call driver free
            }
            self.ptr = null;
            self.size = 0;
        }
    }
};

/// Global GPU context.
var g_backend: BackendType = .cpu;
var g_device_count: u32 = 0;
var g_initialized: bool = false;

// ═══════════════════════════════════════════════════════════════
//  C-ABI exports (for pybind11 wrapping)
// ═══════════════════════════════════════════════════════════════

/// Initialize GPU backend. Returns number of available devices.
export fn hala_gpu_init(preferred: u32) callconv(.C) i32 {
    g_backend = @enumFromInt(preferred);

    // Probe for available GPU devices
    switch (g_backend) {
        .cuda => {
            // TODO: dlopen libcuda.so / nvcuda.dll and query device count
            g_device_count = 0;
        },
        .vulkan => {
            // TODO: vkEnumeratePhysicalDevices
            g_device_count = 0;
        },
        .metal => {
            // TODO: MTLCopyAllDevices
            g_device_count = 0;
        },
        .cpu => {
            g_device_count = 1;
        },
    }

    // Fallback to CPU if no GPU found
    if (g_device_count == 0 and g_backend != .cpu) {
        g_backend = .cpu;
        g_device_count = 1;
    }

    g_initialized = true;
    return @intCast(g_device_count);
}

/// Get current backend type.
export fn hala_gpu_get_backend() callconv(.C) u32 {
    return @intFromEnum(g_backend);
}

/// Get device count.
export fn hala_gpu_device_count() callconv(.C) u32 {
    return g_device_count;
}

/// Allocate device memory.
export fn hala_gpu_malloc(size: usize, device_id: u32) callconv(.C) ?*anyopaque {
    _ = device_id;
    switch (g_backend) {
        .cpu => {
            const mem = std.heap.page_allocator.alignedAlloc(u8, 64, size) catch return null;
            return @ptrCast(mem.ptr);
        },
        else => return null, // TODO: GPU allocation
    }
}

/// Free device memory.
export fn hala_gpu_free(ptr: ?*anyopaque, size: usize, device_id: u32) callconv(.C) void {
    _ = device_id;
    if (ptr) |p| {
        switch (g_backend) {
            .cpu => {
                const aligned: [*]align(64) u8 = @alignCast(@ptrCast(p));
                std.heap.page_allocator.free(aligned[0..size]);
            },
            else => {}, // TODO: GPU free
        }
    }
}

/// Copy host -> device.
export fn hala_gpu_memcpy_h2d(dst: ?*anyopaque, src: ?*const anyopaque, size: usize) callconv(.C) i32 {
    if (dst == null or src == null) return -1;
    switch (g_backend) {
        .cpu => {
            const d: [*]u8 = @ptrCast(dst.?);
            const s: [*]const u8 = @ptrCast(src.?);
            @memcpy(d[0..size], s[0..size]);
            return 0;
        },
        else => return -1,
    }
}

/// Copy device -> host.
export fn hala_gpu_memcpy_d2h(dst: ?*anyopaque, src: ?*const anyopaque, size: usize) callconv(.C) i32 {
    return hala_gpu_memcpy_h2d(dst, src, size);
}

/// GPU matrix multiply (dispatches to appropriate backend).
export fn hala_gpu_matmul(
    a: ?*const c.hala_array_t,
    b: ?*const c.hala_array_t,
) callconv(.C) ?*c.hala_array_t {
    if (a == null or b == null) return null;

    // For CPU backend, delegate to C core matmul
    switch (g_backend) {
        .cpu => {
            return c.hala_matmul(a, b);
        },
        else => {
            // TODO: GPU kernel dispatch
            return c.hala_matmul(a, b); // fallback
        },
    }
}

/// Synchronize device.
export fn hala_gpu_sync(device_id: u32) callconv(.C) i32 {
    _ = device_id;
    switch (g_backend) {
        .cpu => return 0, // no-op for CPU
        else => return 0, // TODO: cudaDeviceSynchronize / vkQueueWaitIdle
    }
}

// ═══════════════════════════════════════════════════════════════
//  Tests
// ═══════════════════════════════════════════════════════════════

test "gpu_init_cpu_fallback" {
    const count = hala_gpu_init(0); // CPU
    try std.testing.expect(count >= 1);
    try std.testing.expectEqual(@as(u32, 0), hala_gpu_get_backend());
}

test "gpu_malloc_free" {
    _ = hala_gpu_init(0);
    const ptr = hala_gpu_malloc(1024, 0);
    try std.testing.expect(ptr != null);
    hala_gpu_free(ptr, 1024, 0);
}
