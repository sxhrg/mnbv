// tests/test_rhi.cpp - Rendering & GPU Abstraction Library tests
#include "test_framework.h"
#include "hola/rhi/render_graph.h"
#include "hola/rhi/compute.h"
#include "hola/rhi/resource_pool.h"
#include <atomic>
#include <vector>

using namespace hola;
using namespace hola::rhi;

// ---- RenderGraph tests ----

TEST(rhi_render_graph_add_compile_execute) {
    RenderGraph graph;

    std::vector<std::string> execution_log;

    graph.declare_resource("color_buf", 64, 64, PixelFormat::RGBA8);
    graph.declare_resource("depth_buf", 64, 64, PixelFormat::R32F);

    auto& geometry_pass = graph.add_pass("geometry", [&]() -> Result<void> {
        execution_log.push_back("geometry");
        auto img = graph.get_resource("color_buf");
        if (img) img->fill(1.0f, 0.0f, 0.0f, 1.0f);
        return {};
    });
    geometry_pass.writes("color_buf");
    geometry_pass.writes("depth_buf");

    auto& lighting_pass = graph.add_pass("lighting", [&]() -> Result<void> {
        execution_log.push_back("lighting");
        return {};
    });
    lighting_pass.reads("color_buf");
    lighting_pass.reads("depth_buf");
    lighting_pass.writes("color_buf");

    auto& post_pass = graph.add_pass("post_process", [&]() -> Result<void> {
        execution_log.push_back("post_process");
        return {};
    });
    post_pass.reads("color_buf");

    ASSERT_EQ(graph.pass_count(), 3);

    auto compile_result = graph.compile();
    ASSERT_TRUE(compile_result.ok());

    auto exec_result = graph.execute();
    ASSERT_TRUE(exec_result.ok());

    // Verify execution order: geometry must come before lighting, lighting before post_process
    ASSERT_EQ(static_cast<i32>(execution_log.size()), 3);

    i32 geom_idx = -1, light_idx = -1, post_idx = -1;
    for (i32 i = 0; i < static_cast<i32>(execution_log.size()); ++i) {
        if (execution_log[i] == "geometry") geom_idx = i;
        if (execution_log[i] == "lighting") light_idx = i;
        if (execution_log[i] == "post_process") post_idx = i;
    }
    ASSERT_TRUE(geom_idx >= 0);
    ASSERT_TRUE(light_idx >= 0);
    ASSERT_TRUE(post_idx >= 0);
    ASSERT_TRUE(geom_idx < light_idx);
    ASSERT_TRUE(light_idx < post_idx);

    // Verify resource was created and filled
    auto color = graph.get_resource("color_buf");
    ASSERT_TRUE(color != nullptr);
    ASSERT_EQ(color->width(), 64);
    ASSERT_EQ(color->height(), 64);

    auto depth = graph.get_resource("depth_buf");
    ASSERT_TRUE(depth != nullptr);

    // Non-existent resource returns nullptr
    ASSERT_TRUE(graph.get_resource("nonexistent") == nullptr);

    return true;
}

TEST(rhi_render_graph_cycle_detection) {
    RenderGraph graph;

    graph.declare_resource("A", 16, 16, PixelFormat::RGBA8);
    graph.declare_resource("B", 16, 16, PixelFormat::RGBA8);

    // Pass 1 writes A, reads B
    auto& pass1 = graph.add_pass("pass1", [&]() -> Result<void> { return {}; });
    pass1.writes("A");
    pass1.reads("B");

    // Pass 2 writes B, reads A -> cycle
    auto& pass2 = graph.add_pass("pass2", [&]() -> Result<void> { return {}; });
    pass2.writes("B");
    pass2.reads("A");

    auto result = graph.compile();
    ASSERT_TRUE(!result.ok());
    ASSERT_TRUE(result.error().code() == StatusCode::InvalidArgument);

    return true;
}

TEST(rhi_render_graph_reset) {
    RenderGraph graph;
    graph.declare_resource("buf", 8, 8, PixelFormat::RGBA8);
    auto& p = graph.add_pass("p", [&]() -> Result<void> { return {}; });
    p.writes("buf");
    ASSERT_EQ(graph.pass_count(), 1);

    graph.reset();
    ASSERT_EQ(graph.pass_count(), 0);
    ASSERT_TRUE(graph.get_resource("buf") == nullptr);

    return true;
}

// ---- ComputeDispatch tests ----

TEST(rhi_compute_dispatch_2d) {
    const i32 W = 64, H = 48;
    std::vector<std::atomic<i32>> grid(W * H);
    for (auto& v : grid) v.store(0);

    ComputeDispatch dispatch;
    dispatch.width = W;
    dispatch.height = H;
    dispatch.tile_size = 16;
    dispatch.kernel = [&](i32 x, i32 y, i32) {
        grid[y * W + x].store(1);
    };

    auto result = dispatch_compute(dispatch);
    ASSERT_TRUE(result.ok());

    // Verify every cell was written
    for (i32 i = 0; i < W * H; ++i) {
        ASSERT_EQ(grid[i].load(), 1);
    }

    return true;
}

TEST(rhi_compute_dispatch_1d) {
    const i32 COUNT = 1000;
    std::vector<std::atomic<i32>> values(COUNT);
    for (auto& v : values) v.store(0);

    auto result = dispatch_1d(COUNT, [&](i32 index, i32) {
        values[index].store(index * 2);
    }, 64);

    ASSERT_TRUE(result.ok());

    for (i32 i = 0; i < COUNT; ++i) {
        ASSERT_EQ(values[i].load(), i * 2);
    }

    return true;
}

TEST(rhi_parallel_for) {
    const i32 N = 500;
    std::vector<std::atomic<i32>> data(N);
    for (auto& v : data) v.store(0);

    auto result = parallel_for(10, 10 + N, [&](i32 idx) {
        data[idx - 10].store(idx);
    });

    ASSERT_TRUE(result.ok());

    for (i32 i = 0; i < N; ++i) {
        ASSERT_EQ(data[i].load(), i + 10);
    }

    return true;
}

// ---- ResourcePool tests ----

TEST(rhi_resource_pool_acquire_release_reuse) {
    ResourcePool pool(16);

    // Acquire an image
    auto img1 = pool.acquire(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(img1 != nullptr);
    ASSERT_EQ(img1->width(), 32);
    ASSERT_EQ(img1->height(), 32);
    ASSERT_EQ(pool.active_count(), 1);
    ASSERT_EQ(pool.pool_size(), 0);

    // Remember the raw pointer for reuse check
    auto* raw_ptr = img1.get();

    // Release it back
    pool.release(img1);
    img1.reset();
    ASSERT_EQ(pool.active_count(), 0);
    ASSERT_EQ(pool.pool_size(), 1);

    // Acquire same dimensions - should reuse
    auto img2 = pool.acquire(32, 32, PixelFormat::RGBA8);
    ASSERT_TRUE(img2 != nullptr);
    ASSERT_TRUE(img2.get() == raw_ptr); // same object reused
    ASSERT_EQ(pool.active_count(), 1);
    ASSERT_EQ(pool.pool_size(), 0);

    // Acquire different dimensions - should create new
    auto img3 = pool.acquire(64, 64, PixelFormat::RGBA8);
    ASSERT_TRUE(img3 != nullptr);
    ASSERT_TRUE(img3.get() != raw_ptr);
    ASSERT_EQ(pool.active_count(), 2);

    return true;
}

TEST(rhi_resource_pool_clear_and_trim) {
    ResourcePool pool(32);

    // Acquire and release several images
    std::vector<std::shared_ptr<img::Image>> images;
    for (i32 i = 0; i < 5; ++i) {
        images.push_back(pool.acquire(16, 16, PixelFormat::RGBA8));
    }
    ASSERT_EQ(pool.active_count(), 5);

    for (auto& img : images) {
        pool.release(img);
    }
    images.clear();
    ASSERT_EQ(pool.active_count(), 0);
    ASSERT_EQ(pool.pool_size(), 5);

    // total_memory should be > 0
    ASSERT_TRUE(pool.total_memory() > 0);

    // Trim to 2
    pool.trim(2);
    ASSERT_EQ(pool.pool_size(), 2);

    // Clear
    pool.clear();
    ASSERT_EQ(pool.pool_size(), 0);
    ASSERT_EQ(pool.total_memory(), (i64)0);

    return true;
}
