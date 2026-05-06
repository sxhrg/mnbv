// tests/test_render_deep.cpp - Deep tests for render engine, preview, and export
#include "test_framework.h"
#include "hola/render/render_engine.h"
#include "hola/render/preview_renderer.h"
#include "hola/render/export_renderer.h"
#include "hola/img/image.h"
#include "hola/img/io.h"
#include "hola/rhi/compositor.h"
#include "hola/core/cancel_token.h"

#include <filesystem>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>

using namespace hola;

// ============================================================
// Helpers
// ============================================================

static std::shared_ptr<img::Image> make_solid(i32 w, i32 h, f32 r, f32 g, f32 b, f32 a = 1.0f) {
    auto res = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!res.ok()) return nullptr;
    auto img = std::move(res).value();
    img->fill(r, g, b, a);
    return img;
}

static SourceProvider make_mock_provider(f32 r, f32 g, f32 b) {
    return [r, g, b](std::string_view, const Rational&,
                     i32 width, i32 height) -> Result<std::shared_ptr<img::Image>> {
        auto img = make_solid(width, height, r, g, b);
        if (!img) return Status::internal("Failed to create image", "test");
        return img;
    };
}

static SourceProvider make_slow_provider(i32 delay_ms) {
    return [delay_ms](std::string_view, const Rational&,
                      i32 width, i32 height) -> Result<std::shared_ptr<img::Image>> {
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        auto img = make_solid(width, height, 0.5f, 0.5f, 0.5f);
        if (!img) return Status::internal("Failed to create image", "test");
        return img;
    };
}

// ============================================================
// RenderEngine tests
// ============================================================

TEST(render_deep_engine_basic) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(1.0f, 0.0f, 0.0f));

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 64;
    req.height = 64;

    auto result = engine.render_frame(req);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);
    ASSERT_EQ(result.value().image->width(), 64);
    ASSERT_EQ(result.value().image->height(), 64);
    ASSERT_TRUE(!result.value().from_cache);
    ASSERT_EQ(engine.total_frames_rendered(), 1);
    return true;
}

TEST(render_deep_engine_cache_hit) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(0.0f, 1.0f, 0.0f));
    engine.enable_cache(true);

    RenderRequest req;
    req.time = Rational(1, 24);
    req.width = 32;
    req.height = 32;

    // First render: cache miss
    auto r1 = engine.render_frame(req);
    ASSERT_TRUE(r1.ok());
    ASSERT_TRUE(!r1.value().from_cache);
    ASSERT_EQ(engine.cache_hits(), 0);
    ASSERT_EQ(engine.cache_size(), 1);

    // Second render same time: cache hit
    auto r2 = engine.render_frame(req);
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(r2.value().from_cache);
    ASSERT_EQ(engine.cache_hits(), 1);
    ASSERT_EQ(engine.total_frames_rendered(), 2);
    return true;
}

TEST(render_deep_engine_clear_cache) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(0.0f, 0.0f, 1.0f));

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 16;
    req.height = 16;

    engine.render_frame(req);
    ASSERT_EQ(engine.cache_size(), 1);

    engine.clear_cache();
    ASSERT_EQ(engine.cache_size(), 0);

    // Render again: should be a miss
    auto r = engine.render_frame(req);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(!r.value().from_cache);
    return true;
}

TEST(render_deep_engine_stats) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(0.5f, 0.5f, 0.5f));
    engine.enable_cache(false);

    RenderRequest req;
    req.width = 16;
    req.height = 16;

    for (i32 i = 0; i < 5; ++i) {
        req.time = Rational(i, 24);
        auto r = engine.render_frame(req);
        ASSERT_TRUE(r.ok());
    }

    ASSERT_EQ(engine.total_frames_rendered(), 5);
    ASSERT_EQ(engine.cache_hits(), 0);
    ASSERT_TRUE(engine.average_render_time_ms() >= 0);
    return true;
}

TEST(render_deep_engine_composite) {
    RenderEngine engine;

    auto bg = make_solid(64, 64, 0.0f, 0.0f, 0.0f, 1.0f);
    auto fg = make_solid(64, 64, 1.0f, 0.0f, 0.0f, 0.5f);
    ASSERT_TRUE(bg != nullptr);
    ASSERT_TRUE(fg != nullptr);

    rhi::CompositeLayer layer_bg;
    layer_bg.image = bg;
    layer_bg.opacity = 1.0f;
    layer_bg.visible = true;

    rhi::CompositeLayer layer_fg;
    layer_fg.image = fg;
    layer_fg.opacity = 0.5f;
    layer_fg.visible = true;

    std::vector<rhi::CompositeLayer> layers = {layer_bg, layer_fg};

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 64;
    req.height = 64;

    auto result = engine.render_composite(layers, req);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().image != nullptr);
    ASSERT_EQ(result.value().image->width(), 64);
    ASSERT_EQ(result.value().image->height(), 64);
    return true;
}

TEST(render_deep_engine_node_graph_unsupported) {
    RenderEngine engine;
    RenderRequest req;
    req.time = Rational(0, 1);

    auto result = engine.render_node_graph(0, req);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Unsupported);
    return true;
}

TEST(render_deep_engine_no_provider) {
    RenderEngine engine;
    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 16;
    req.height = 16;

    auto result = engine.render_frame(req);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::FailedPrecondition);
    return true;
}

TEST(render_deep_engine_signal) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(1.0f, 1.0f, 1.0f));

    i32 signal_count = 0;
    engine.on_frame_rendered.connect([&](RenderResult) {
        ++signal_count;
    });

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 8;
    req.height = 8;

    engine.render_frame(req);
    engine.render_frame(req); // cache hit also fires signal
    ASSERT_EQ(signal_count, 2);
    return true;
}

TEST(render_deep_engine_cancel) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(1.0f, 0.0f, 0.0f));

    engine.cancel();

    // After cancel, a fresh token is created, so new renders should work
    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 8;
    req.height = 8;

    auto result = engine.render_frame(req);
    ASSERT_TRUE(result.ok());
    return true;
}

// ============================================================
// PreviewRenderer tests
// ============================================================

TEST(render_deep_preview_basic) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(0.2f, 0.4f, 0.6f));
    engine.enable_cache(false);

    PreviewRenderer preview(engine, 1);

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 32;
    req.height = 32;

    std::atomic<bool> got_frame{false};
    preview.on_frame_ready.connect([&](std::shared_ptr<img::Image>) {
        got_frame = true;
    });

    preview.request_frame(req);

    // Wait for the frame to be rendered (up to 2 seconds)
    for (i32 i = 0; i < 200 && !got_frame; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    ASSERT_TRUE(got_frame.load());
    auto frame = preview.latest_frame();
    ASSERT_TRUE(frame != nullptr);
    return true;
}

TEST(render_deep_preview_dropped_frames) {
    RenderEngine engine;
    engine.set_source_provider(make_slow_provider(50));
    engine.enable_cache(false);

    PreviewRenderer preview(engine, 1);

    // Flood with requests - some should be dropped
    for (i32 i = 0; i < 20; ++i) {
        RenderRequest req;
        req.time = Rational(i, 24);
        req.width = 16;
        req.height = 16;
        preview.request_frame(req);
    }

    // Wait for pending to drain
    for (i32 i = 0; i < 300 && preview.pending_requests() > 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    ASSERT_TRUE(preview.dropped_frames() > 0);
    return true;
}

TEST(render_deep_preview_disabled) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(1.0f, 1.0f, 1.0f));

    PreviewRenderer preview(engine, 1);
    preview.set_enabled(false);

    RenderRequest req;
    req.time = Rational(0, 1);
    req.width = 8;
    req.height = 8;

    preview.request_frame(req);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    ASSERT_TRUE(preview.latest_frame() == nullptr);
    return true;
}

// ============================================================
// ExportRenderer tests
// ============================================================

TEST(render_deep_export_basic) {
    RenderEngine engine;
    engine.set_source_provider(make_mock_provider(0.8f, 0.2f, 0.1f));
    engine.enable_cache(false);

    ExportRenderer exporter(engine);

    std::string tmp_dir = std::filesystem::temp_directory_path().string() + "/hola_test_export";
    std::filesystem::remove_all(tmp_dir);

    ExportConfig config;
    config.output_dir = tmp_dir;
    config.filename_pattern = "frame_%06d";
    config.format = "bmp";
    config.width = 16;
    config.height = 16;
    config.frame_rate = Rational(24, 1);
    config.start_time = Rational(0, 1);
    config.end_time = Rational(5, 24);  // 5 frames at 24fps
    config.quality = RenderRequest::Quality::Full;

    // Track progress
    std::vector<ExportStats> progress_updates;
    exporter.on_progress.connect([&](ExportStats s) {
        progress_updates.push_back(s);
    });

    bool completed = false;
    exporter.on_complete.connect([&]() {
        completed = true;
    });

    auto result = exporter.execute(config);
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(completed);

    // Verify files created
    for (i32 i = 0; i < 5; ++i) {
        char name[256];
        std::snprintf(name, sizeof(name), "frame_%06d.bmp", i);
        std::string path = tmp_dir + "/" + name;
        ASSERT_TRUE(std::filesystem::exists(path));
    }

    // Verify progress updates
    ASSERT_TRUE(!progress_updates.empty());
    ASSERT_EQ(progress_updates.back().frames_rendered, 5);
    ASSERT_EQ(progress_updates.back().total_frames, 5);
    ASSERT_TRUE(progress_updates.back().progress_percent > 99.0f);

    // Verify final stats
    auto final_stats = exporter.stats();
    ASSERT_EQ(final_stats.frames_rendered, 5);
    ASSERT_TRUE(final_stats.avg_frame_ms >= 0);

    // Cleanup
    std::filesystem::remove_all(tmp_dir);
    return true;
}

TEST(render_deep_export_cancel) {
    RenderEngine engine;
    engine.set_source_provider(make_slow_provider(20));
    engine.enable_cache(false);

    ExportRenderer exporter(engine);

    std::string tmp_dir = std::filesystem::temp_directory_path().string() + "/hola_test_export_cancel";
    std::filesystem::remove_all(tmp_dir);

    ExportConfig config;
    config.output_dir = tmp_dir;
    config.filename_pattern = "frame_%06d";
    config.format = "ppm";
    config.width = 8;
    config.height = 8;
    config.frame_rate = Rational(24, 1);
    config.start_time = Rational(0, 1);
    config.end_time = Rational(100, 24);  // 100 frames - we'll cancel early
    config.quality = RenderRequest::Quality::Draft;

    auto cancel = std::make_shared<CancelToken>();

    // Cancel after a short delay
    std::thread cancel_thread([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        cancel->cancel();
    });

    auto result = exporter.execute(config, cancel);
    cancel_thread.join();

    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::Cancelled);

    // Should have rendered some but not all frames
    auto stats = exporter.stats();
    ASSERT_TRUE(stats.frames_rendered > 0);
    ASSERT_TRUE(stats.frames_rendered < 100);

    // Cleanup
    std::filesystem::remove_all(tmp_dir);
    return true;
}

TEST(render_deep_export_invalid_config) {
    RenderEngine engine;
    ExportRenderer exporter(engine);

    // Empty output dir
    ExportConfig config;
    config.output_dir = "";
    config.start_time = Rational(0, 1);
    config.end_time = Rational(1, 1);
    auto r1 = exporter.execute(config);
    ASSERT_TRUE(!r1.ok());

    // End before start
    config.output_dir = std::filesystem::temp_directory_path().string() + "/hola_test_invalid";
    config.start_time = Rational(5, 1);
    config.end_time = Rational(1, 1);
    auto r2 = exporter.execute(config);
    ASSERT_TRUE(!r2.ok());
    return true;
}
