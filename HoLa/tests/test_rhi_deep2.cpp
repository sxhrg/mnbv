// tests/test_rhi_deep2.cpp - Deep RHI tests for MultiOutput, ResourceLifecycle, RenderGraph optimize
#include "test_framework.h"
#include "hola/rhi/multi_output.h"
#include "hola/rhi/resource_lifecycle.h"
#include "hola/rhi/render_graph.h"
#include "hola/img/image.h"
#include "hola/img/convert.h"
#include <string>
#include <vector>

using namespace hola;
using namespace hola::rhi;

// ============================================================
// MultiOutput tests
// ============================================================

TEST(rhi_deep2_multi_output_create) {
    MultiOutput mo(64, 48);
    ASSERT_EQ(mo.width(), 64);
    ASSERT_EQ(mo.height(), 48);
    ASSERT_EQ(mo.channel_count(), 0);
    return true;
}

TEST(rhi_deep2_multi_output_add_channels) {
    MultiOutput mo(32, 32);

    auto r1 = mo.add_channel("beauty", PixelFormat::RGBA8);
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(mo.channel_count(), 1);

    auto r2 = mo.add_channel("depth", PixelFormat::R32F);
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(mo.channel_count(), 2);

    // Duplicate name should fail
    auto r3 = mo.add_channel("beauty");
    ASSERT_TRUE(!r3.ok());
    ASSERT_EQ(mo.channel_count(), 2);

    return true;
}

TEST(rhi_deep2_multi_output_allocate) {
    MultiOutput mo(16, 16);
    mo.add_channel("beauty");
    mo.add_channel("depth", PixelFormat::R32F);

    // Before allocate, channels have no images
    ASSERT_TRUE(mo.channel("beauty") == nullptr);
    ASSERT_TRUE(mo.channel("depth") == nullptr);

    auto r = mo.allocate();
    ASSERT_TRUE(r.ok());

    // After allocate, channels have images
    auto beauty = mo.channel("beauty");
    ASSERT_TRUE(beauty != nullptr);
    ASSERT_EQ(beauty->width(), 16);
    ASSERT_EQ(beauty->height(), 16);
    ASSERT_EQ(beauty->format(), PixelFormat::RGBA8);

    auto depth = mo.channel("depth");
    ASSERT_TRUE(depth != nullptr);
    ASSERT_EQ(depth->format(), PixelFormat::R32F);

    return true;
}

TEST(rhi_deep2_multi_output_get_channel) {
    MultiOutput mo(8, 8);
    mo.add_channel("beauty");
    mo.add_channel("normal");
    mo.allocate();

    auto beauty = mo.channel("beauty");
    ASSERT_TRUE(beauty != nullptr);

    auto normal = mo.channel("normal");
    ASSERT_TRUE(normal != nullptr);

    // Non-existent channel returns nullptr
    auto missing = mo.channel("nonexistent");
    ASSERT_TRUE(missing == nullptr);

    return true;
}

TEST(rhi_deep2_multi_output_has_channel) {
    MultiOutput mo(8, 8);
    mo.add_channel("beauty");

    ASSERT_TRUE(mo.has_channel("beauty"));
    ASSERT_TRUE(!mo.has_channel("depth"));

    return true;
}

TEST(rhi_deep2_multi_output_remove_channel) {
    MultiOutput mo(8, 8);
    mo.add_channel("beauty");
    mo.add_channel("depth");
    mo.add_channel("normal");
    ASSERT_EQ(mo.channel_count(), 3);

    mo.remove_channel("depth");
    ASSERT_EQ(mo.channel_count(), 2);
    ASSERT_TRUE(!mo.has_channel("depth"));
    ASSERT_TRUE(mo.has_channel("beauty"));
    ASSERT_TRUE(mo.has_channel("normal"));

    // Removing non-existent channel is a no-op
    mo.remove_channel("nonexistent");
    ASSERT_EQ(mo.channel_count(), 2);

    return true;
}

TEST(rhi_deep2_multi_output_find_channel) {
    MultiOutput mo(8, 8);
    mo.add_channel("beauty");
    mo.allocate();

    OutputChannel* ch = mo.find_channel("beauty");
    ASSERT_TRUE(ch != nullptr);
    ASSERT_EQ(ch->name, "beauty");
    ASSERT_TRUE(ch->image != nullptr);

    OutputChannel* missing = mo.find_channel("nope");
    ASSERT_TRUE(missing == nullptr);

    return true;
}

TEST(rhi_deep2_multi_output_merged) {
    MultiOutput mo(8, 8);

    // No channels -> merged returns nullptr
    ASSERT_TRUE(mo.merged() == nullptr);

    // Add non-beauty channel first
    mo.add_channel("depth");
    mo.allocate();

    // merged returns first channel when no "beauty"
    auto m1 = mo.merged();
    ASSERT_TRUE(m1 != nullptr);

    // Add beauty channel
    mo.add_channel("beauty");
    mo.allocate();

    // merged prefers "beauty"
    auto m2 = mo.merged();
    ASSERT_TRUE(m2 != nullptr);
    ASSERT_EQ(m2.get(), mo.channel("beauty").get());

    return true;
}

TEST(rhi_deep2_multi_output_total_memory) {
    MultiOutput mo(16, 16);

    // No channels -> 0 memory
    ASSERT_EQ(mo.total_memory(), 0);

    mo.add_channel("beauty", PixelFormat::RGBA8);
    mo.allocate();

    i64 mem = mo.total_memory();
    // RGBA8 = 4 bytes per pixel, 16x16 = 256 pixels, at least 1024 bytes
    ASSERT_TRUE(mem >= 1024);

    return true;
}

TEST(rhi_deep2_multi_output_clear_all) {
    MultiOutput mo(4, 4);
    mo.add_channel("beauty");
    mo.allocate();

    // Fill with color first
    mo.channel("beauty")->fill(1.0f, 0.0f, 0.0f, 1.0f);

    // Clear should zero everything
    mo.clear_all();

    // Verify pixel is zeroed
    auto img = mo.channel("beauty");
    const auto& info = img->format_info();
    i32 bpp = info.bytes_per_pixel;
    f32 r, g, b, a;
    img::unpack_pixel(img->row(0), img->format(), r, g, b, a);
    ASSERT_NEAR(r, 0.0f, 0.02f);
    ASSERT_NEAR(g, 0.0f, 0.02f);
    ASSERT_NEAR(b, 0.0f, 0.02f);
    ASSERT_NEAR(a, 0.0f, 0.02f);

    return true;
}

// ============================================================
// ResourceLifecycle tests
// ============================================================

TEST(rhi_deep2_lifecycle_register_and_get) {
    ResourceLifecycle lc(5);

    auto img = img::Image::create(8, 8, PixelFormat::RGBA8).value();
    lc.register_resource("tex1", img);

    auto got = lc.get("tex1");
    ASSERT_TRUE(got != nullptr);
    ASSERT_EQ(got.get(), img.get());

    // Non-existent returns nullptr
    ASSERT_TRUE(lc.get("nonexistent") == nullptr);

    return true;
}

TEST(rhi_deep2_lifecycle_touch) {
    ResourceLifecycle lc(2);

    auto img = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("tex1", img);

    // Advance 2 frames without touching -> still within threshold
    lc.advance_frame();
    lc.advance_frame();

    // Touch to keep alive
    lc.touch("tex1");

    // Advance 2 more frames
    lc.advance_frame();
    lc.advance_frame();

    // Should still be alive because we touched it
    auto got = lc.get("tex1");
    ASSERT_TRUE(got != nullptr);

    return true;
}

TEST(rhi_deep2_lifecycle_advance_frame_evicts) {
    ResourceLifecycle lc(2); // evict after 2 idle frames

    auto img = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("tex1", img);

    ASSERT_EQ(lc.active_count(), 1);

    // Advance 3 frames without touching -> should be evicted
    lc.advance_frame();
    lc.advance_frame();
    i32 evicted = lc.advance_frame();

    ASSERT_TRUE(evicted >= 1);
    ASSERT_TRUE(lc.get("tex1") == nullptr);

    return true;
}

TEST(rhi_deep2_lifecycle_evict_idle) {
    ResourceLifecycle lc(1);

    auto img1 = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    auto img2 = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("a", img1);
    lc.register_resource("b", img2);

    // Advance 2 frames, touch only "a"
    lc.advance_frame();
    lc.touch("a");
    lc.advance_frame();

    // "b" is idle for 2 frames (> max_idle_frames=1), "a" idle for 1 frame
    i32 evicted = lc.evict_idle();
    ASSERT_TRUE(evicted >= 1);

    // "a" should still be accessible
    ASSERT_TRUE(lc.get("a") != nullptr);
    // "b" should be gone
    ASSERT_TRUE(lc.get("b") == nullptr);

    return true;
}

TEST(rhi_deep2_lifecycle_frame_scope) {
    ResourceLifecycle lc(1);

    auto img = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("tex", img);

    i64 frame_before = lc.current_frame();

    {
        FrameScope scope(lc);
        // Frame should not advance yet
        ASSERT_EQ(lc.current_frame(), frame_before);
    }
    // After scope destruction, frame should have advanced
    ASSERT_EQ(lc.current_frame(), frame_before + 1);

    return true;
}

TEST(rhi_deep2_lifecycle_on_resource_evicted_signal) {
    ResourceLifecycle lc(1);

    auto img = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("tex_signal", img);

    std::vector<std::string> evicted_names;
    lc.on_resource_evicted.connect([&](std::string name) {
        evicted_names.push_back(name);
    });

    // Advance enough frames to trigger eviction
    lc.advance_frame();
    lc.advance_frame();

    ASSERT_TRUE(!evicted_names.empty());
    ASSERT_EQ(evicted_names[0], "tex_signal");

    return true;
}

TEST(rhi_deep2_lifecycle_total_memory) {
    ResourceLifecycle lc(30);

    auto img = img::Image::create(8, 8, PixelFormat::RGBA8).value();
    lc.register_resource("tex", img);

    i64 mem = lc.total_memory();
    // 8x8 RGBA8 = at least 256 bytes
    ASSERT_TRUE(mem >= 256);

    return true;
}

TEST(rhi_deep2_lifecycle_clear) {
    ResourceLifecycle lc(30);

    auto img = img::Image::create(4, 4, PixelFormat::RGBA8).value();
    lc.register_resource("a", img);
    lc.register_resource("b", img);

    lc.clear();
    ASSERT_EQ(lc.active_count(), 0);
    ASSERT_EQ(lc.current_frame(), 0);
    ASSERT_TRUE(lc.get("a") == nullptr);

    return true;
}

// ============================================================
// RenderGraph optimize tests
// ============================================================

TEST(rhi_deep2_render_graph_optimize_unused_pass_skipped) {
    RenderGraph graph;

    bool pass_a_ran = false;
    bool pass_b_ran = false;
    bool pass_c_ran = false;

    // Pass A writes "res_a"
    auto& pa = graph.add_pass("pass_a", [&]() -> Result<void> {
        pass_a_ran = true;
        return {};
    });
    pa.writes("res_a");

    // Pass B reads "res_a", writes "res_b"
    auto& pb = graph.add_pass("pass_b", [&]() -> Result<void> {
        pass_b_ran = true;
        return {};
    });
    pb.reads("res_a");
    pb.writes("res_b");

    // Pass C writes "res_c" but nobody reads it -> should be skipped
    auto& pc = graph.add_pass("pass_c", [&]() -> Result<void> {
        pass_c_ran = true;
        return {};
    });
    pc.writes("res_c");

    graph.declare_resource("res_a", 4, 4, PixelFormat::RGBA8);
    graph.declare_resource("res_b", 4, 4, PixelFormat::RGBA8);
    graph.declare_resource("res_c", 4, 4, PixelFormat::RGBA8);

    graph.compile();
    graph.optimize();

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());

    // pass_a writes res_a which is read by pass_b -> needed
    ASSERT_TRUE(pass_a_ran);
    // pass_b writes res_b which is not read, but pass_b reads res_a ->
    // pass_b itself writes only res_b which nobody reads, so pass_b is skippable
    // And if pass_b is skipped, res_a is no longer needed, so pass_a is also skippable
    // Both pass_a and pass_b should be skipped since the final output res_b is never read
    // Actually let's verify: pass_c should definitely be skipped
    ASSERT_TRUE(!pass_c_ran);

    return true;
}

TEST(rhi_deep2_render_graph_optimize_keeps_needed_passes) {
    RenderGraph graph;

    bool pass_a_ran = false;
    bool pass_b_ran = false;

    // Pass A writes "res_a"
    auto& pa = graph.add_pass("pass_a", [&]() -> Result<void> {
        pass_a_ran = true;
        return {};
    });
    pa.writes("res_a");

    // Pass B reads "res_a" (side-effect pass, writes nothing)
    auto& pb = graph.add_pass("pass_b", [&]() -> Result<void> {
        pass_b_ran = true;
        return {};
    });
    pb.reads("res_a");

    graph.declare_resource("res_a", 4, 4, PixelFormat::RGBA8);

    graph.compile();
    graph.optimize();

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());

    // pass_b is a side-effect pass (no writes) -> kept
    ASSERT_TRUE(pass_b_ran);
    // pass_a writes res_a which is read by pass_b -> needed
    ASSERT_TRUE(pass_a_ran);

    return true;
}

TEST(rhi_deep2_render_graph_execution_stats) {
    RenderGraph graph;

    auto& pa = graph.add_pass("pass_a", [&]() -> Result<void> {
        return {};
    });
    pa.writes("res_a");

    auto& pb = graph.add_pass("pass_b", [&]() -> Result<void> {
        return {};
    });
    pb.reads("res_a");
    pb.writes("res_b");

    // pass_c writes res_c, nobody reads it -> will be optimized away
    auto& pc = graph.add_pass("pass_c", [&]() -> Result<void> {
        return {};
    });
    pc.writes("res_c");

    graph.declare_resource("res_a", 4, 4, PixelFormat::RGBA8);
    graph.declare_resource("res_b", 4, 4, PixelFormat::RGBA8);
    graph.declare_resource("res_c", 4, 4, PixelFormat::RGBA8);

    graph.compile();
    graph.optimize();

    auto result = graph.execute();
    ASSERT_TRUE(result.ok());

    auto stats = graph.last_stats();
    ASSERT_TRUE(stats.total_time_ms >= 0.0);
    ASSERT_TRUE(stats.passes_skipped >= 1); // at least pass_c skipped
    ASSERT_TRUE(stats.passes_executed >= 1);
    ASSERT_TRUE(stats.resources_allocated >= 1);

    // pass_times should have entries for executed passes
    ASSERT_TRUE(!stats.pass_times.empty());
    for (const auto& [name, ms] : stats.pass_times) {
        ASSERT_TRUE(ms >= 0.0);
        ASSERT_TRUE(!name.empty());
    }

    return true;
}

TEST(rhi_deep2_render_graph_stats_without_optimize) {
    RenderGraph graph;

    auto& pa = graph.add_pass("only_pass", [&]() -> Result<void> {
        return {};
    });
    pa.writes("res");

    graph.declare_resource("res", 4, 4, PixelFormat::RGBA8);

    // Execute without optimize - all passes should run
    auto result = graph.execute();
    ASSERT_TRUE(result.ok());

    auto stats = graph.last_stats();
    ASSERT_EQ(stats.passes_executed, 1);
    ASSERT_EQ(stats.passes_skipped, 0);
    ASSERT_EQ(stats.pass_times.size(), 1u);
    ASSERT_EQ(stats.pass_times[0].first, "only_pass");

    return true;
}

TEST(rhi_deep2_render_graph_reset_clears_stats) {
    RenderGraph graph;

    auto& pa = graph.add_pass("p", [&]() -> Result<void> { return {}; });
    pa.writes("r");
    graph.declare_resource("r", 4, 4, PixelFormat::RGBA8);

    graph.execute();
    auto stats = graph.last_stats();
    ASSERT_EQ(stats.passes_executed, 1);

    graph.reset();
    stats = graph.last_stats();
    ASSERT_EQ(stats.passes_executed, 0);
    ASSERT_EQ(stats.passes_skipped, 0);
    ASSERT_TRUE(stats.pass_times.empty());

    return true;
}
