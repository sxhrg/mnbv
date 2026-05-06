//! Minimal C-ABI export aggregator for the loadable `hala_zig` shared library.
//!
//! This shared library is intended to be loaded via `ctypes` as an optional
//! backend. Keep it independent of the C core (hala_core) so it can be loaded
//! without requiring additional native dependencies.

pub const memory = @import("array/memory.zig");
pub const parallel = @import("parallel/threadpool.zig");

comptime {
    // Memory exports
    _ = &memory.hala_zig_alloc;
    _ = &memory.hala_zig_free;
    _ = &memory.hala_zig_alloc_stats;

    // Parallel exports
    _ = &parallel.hala_parallel_init;
    _ = &parallel.hala_parallel_shutdown;
    _ = &parallel.hala_parallel_for;
    _ = &parallel.hala_parallel_num_threads;
}

