//! C-ABI export aggregator for all Zig modules.
//!
//! This file re-exports all public C-ABI functions from Zig modules
//! so the linker can find them when building the unified hala_zig library.

// ── Array engine ──
pub const dtype = @import("array/dtype.zig");
pub const memory = @import("array/memory.zig");
pub const tensor = @import("array/tensor.zig");
pub const simd_ops = @import("simd/ops.zig");
pub const broadcast = @import("broadcast/rules.zig");

// ── Numeric ──
pub const integration = @import("numeric/integration.zig");
pub const interpolation = @import("numeric/interpolation.zig");
pub const rootfinding = @import("numeric/rootfinding.zig");
pub const ode = @import("numeric/ode.zig");

// ── Optimization ──
pub const optimizer = @import("optim/optimizer.zig");
pub const optim_advanced = @import("optim/advanced.zig");

// ── Statistics ──
pub const distributions = @import("stats/distributions.zig");
pub const mcmc = @import("stats/mcmc.zig");

// ── Signal processing ──
pub const dsp = @import("signal/dsp.zig");
pub const wavelets = @import("signal/wavelets.zig");

// ── Image processing ──
pub const image_processing = @import("image/processing.zig");
pub const image_advanced = @import("image/advanced.zig");

// ── Machine learning ──
pub const ml_algorithms = @import("ml/algorithms.zig");

// ── Deep learning ──
pub const autograd = @import("dl/autograd.zig");
pub const dl_layers = @import("dl/layers.zig");

// ── Control systems ──
pub const control_systems = @import("control/systems.zig");
pub const control_advanced = @import("control/advanced.zig");

// ── Physics simulation ──
pub const physics_sim = @import("physics/simulation.zig");
pub const physics_advanced = @import("physics/advanced.zig");

// ── Sparse matrices ──
pub const sparse_matrix = @import("sparse/matrix.zig");

// ── Finance ──
pub const finance_quant = @import("finance/quant.zig");
pub const finance_advanced = @import("finance/advanced.zig");

// ── Geometry ──
pub const geometry = @import("geometry/computational.zig");

// ── Robotics ──
pub const kinematics = @import("robotics/kinematics.zig");
pub const planning = @import("robotics/planning.zig");

// ── Communications ──
pub const digital_comm = @import("comm/digital.zig");
pub const comm_advanced = @import("comm/advanced.zig");

// ── Computer vision ──
pub const cv_vision = @import("cv/vision.zig");

// ── Simulation engine ──
pub const simulate_engine = @import("simulate/engine.zig");

// ── Platform ──
pub const gpu = @import("gpu/backend.zig");
pub const parallel = @import("parallel/threadpool.zig");
pub const audio = @import("audio/io.zig");

// Force export all C-ABI functions
comptime {
    // GPU exports
    _ = &gpu.hala_gpu_init;
    _ = &gpu.hala_gpu_get_backend;
    _ = &gpu.hala_gpu_device_count;
    _ = &gpu.hala_gpu_malloc;
    _ = &gpu.hala_gpu_free;
    _ = &gpu.hala_gpu_memcpy_h2d;
    _ = &gpu.hala_gpu_memcpy_d2h;
    _ = &gpu.hala_gpu_matmul;
    _ = &gpu.hala_gpu_sync;

    // Parallel exports
    _ = &parallel.hala_parallel_init;
    _ = &parallel.hala_parallel_shutdown;
    _ = &parallel.hala_parallel_for;
    _ = &parallel.hala_parallel_num_threads;

    // Audio exports
    _ = &audio.hala_audio_read_wav;
    _ = &audio.hala_audio_write_wav;

    // Memory exports
    _ = &memory.hala_zig_alloc;
    _ = &memory.hala_zig_free;
    _ = &memory.hala_zig_alloc_stats;
}
