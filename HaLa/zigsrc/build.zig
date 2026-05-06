const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

    // ══════════════════════════════════════════════════════════════
    //  Core: hala_zig — unified static library for all Zig modules
    // ══════════════════════════════════════════════════════════════
    const hala_zig = b.addSharedLibrary(.{
        .name = "hala_zig",
        .root_source_file = b.path("src/exports_shared.zig"),
        .target = target,
        .optimize = optimize,
    });
    hala_zig.addIncludePath(b.path("../csrc/include"));
    hala_zig.linkLibC();
    b.installArtifact(hala_zig);

    const hala_zig_all = b.addStaticLibrary(.{
        .name = "hala_zig_all",
        .root_source_file = b.path("src/exports.zig"),
        .target = target,
        .optimize = optimize,
    });
    hala_zig_all.addIncludePath(b.path("../csrc/include"));
    hala_zig_all.linkLibC();
    b.installArtifact(hala_zig_all);

    // ══════════════════════════════════════════════════════════════
    //  Tests — one test per module
    // ══════════════════════════════════════════════════════════════
    const test_step = b.step("test", "Run all unit tests");

    const test_modules = .{
        // Array engine
        .{ "test-dtype", "src/array/dtype.zig" },
        .{ "test-memory", "src/array/memory.zig" },
        .{ "test-tensor", "src/array/tensor.zig" },
        .{ "test-simd", "src/simd/ops.zig" },
        .{ "test-broadcast", "src/broadcast/rules.zig" },
        // Numeric
        .{ "test-integration", "src/numeric/integration.zig" },
        .{ "test-interpolation", "src/numeric/interpolation.zig" },
        .{ "test-rootfinding", "src/numeric/rootfinding.zig" },
        .{ "test-ode", "src/numeric/ode.zig" },
        // Optimization
        .{ "test-optimizer", "src/optim/optimizer.zig" },
        .{ "test-optim-advanced", "src/optim/advanced.zig" },
        // Statistics
        .{ "test-distributions", "src/stats/distributions.zig" },
        .{ "test-mcmc", "src/stats/mcmc.zig" },
        // Signal processing
        .{ "test-dsp", "src/signal/dsp.zig" },
        .{ "test-wavelets", "src/signal/wavelets.zig" },
        // Image processing
        .{ "test-image", "src/image/processing.zig" },
        .{ "test-image-advanced", "src/image/advanced.zig" },
        // Machine learning
        .{ "test-ml", "src/ml/algorithms.zig" },
        // Deep learning
        .{ "test-autograd", "src/dl/autograd.zig" },
        .{ "test-dl-layers", "src/dl/layers.zig" },
        // Control systems
        .{ "test-control", "src/control/systems.zig" },
        .{ "test-control-advanced", "src/control/advanced.zig" },
        // Physics
        .{ "test-physics", "src/physics/simulation.zig" },
        .{ "test-physics-advanced", "src/physics/advanced.zig" },
        // Sparse
        .{ "test-sparse", "src/sparse/matrix.zig" },
        // Finance
        .{ "test-finance", "src/finance/quant.zig" },
        .{ "test-finance-advanced", "src/finance/advanced.zig" },
        // Geometry
        .{ "test-geometry", "src/geometry/computational.zig" },
        // Robotics
        .{ "test-kinematics", "src/robotics/kinematics.zig" },
        .{ "test-planning", "src/robotics/planning.zig" },
        // Communications
        .{ "test-comm", "src/comm/digital.zig" },
        .{ "test-comm-advanced", "src/comm/advanced.zig" },
        // Computer vision
        .{ "test-cv", "src/cv/vision.zig" },
        // Simulation
        .{ "test-simulate", "src/simulate/engine.zig" },
        // Platform
        .{ "test-gpu", "src/gpu/backend.zig" },
        .{ "test-parallel", "src/parallel/threadpool.zig" },
    };

    inline for (test_modules) |mod| {
        const t = b.addTest(.{
            .name = mod[0],
            .root_source_file = b.path(mod[1]),
            .target = target,
            .optimize = optimize,
        });
        // Link C for modules that need it
        if (std.mem.indexOf(u8, mod[1], "gpu") != null or
            std.mem.indexOf(u8, mod[1], "parallel") != null or
            std.mem.indexOf(u8, mod[1], "audio") != null)
        {
            t.addIncludePath(b.path("../csrc/include"));
            t.linkLibC();
        }
        test_step.dependOn(&b.addRunArtifact(t).step);
    }

    // ══════════════════════════════════════════════════════════════
    //  Individual library targets (for selective linking)
    // ══════════════════════════════════════════════════════════════

    // GPU backend
    const gpu_lib = b.addStaticLibrary(.{
        .name = "hala_gpu",
        .root_source_file = b.path("src/gpu/backend.zig"),
        .target = target,
        .optimize = optimize,
    });
    gpu_lib.addIncludePath(b.path("../csrc/include"));
    gpu_lib.linkLibC();
    b.installArtifact(gpu_lib);

    // Parallel runtime
    const parallel_lib = b.addStaticLibrary(.{
        .name = "hala_parallel",
        .root_source_file = b.path("src/parallel/threadpool.zig"),
        .target = target,
        .optimize = optimize,
    });
    parallel_lib.addIncludePath(b.path("../csrc/include"));
    parallel_lib.linkLibC();
    b.installArtifact(parallel_lib);

    // Audio I/O
    const audio_lib = b.addStaticLibrary(.{
        .name = "hala_audio_io",
        .root_source_file = b.path("src/audio/io.zig"),
        .target = target,
        .optimize = optimize,
    });
    audio_lib.addIncludePath(b.path("../csrc/include"));
    audio_lib.linkLibC();
    b.installArtifact(audio_lib);
}
