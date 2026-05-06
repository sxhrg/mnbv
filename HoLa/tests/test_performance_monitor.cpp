// tests/test_performance_monitor.cpp
#include "test_framework.h"

#include "hola/core/performance_monitor.h"

#include <cmath>
#include <string>
#include <thread>

using namespace hola;

static void sleep_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

TEST(performance_time_point_elapsed) {
    auto t1 = TimePoint::now();
    sleep_ms(10);
    auto t2 = TimePoint::now();

    ASSERT_TRUE(t2 > t1);
    f64 elapsed = t2.elapsed_ms_since(t1);
    ASSERT_TRUE(elapsed >= 5.0 && elapsed < 100.0);
    return true;
}

TEST(performance_fps_counter_constant_rate) {
    FPSCounter fps;
    for (int i = 0; i < 100; ++i) {
        fps.update(16.67);
    }

    ASSERT_EQ(fps.history_count(), 100);
    ASSERT_TRUE(std::abs(fps.current_fps() - 60.0) < 1.0);
    ASSERT_TRUE(std::abs(fps.average_fps() - 60.0) < 1.0);
    ASSERT_TRUE(fps.min_fps() > 50.0);
    ASSERT_TRUE(fps.max_fps() < 70.0);

    fps.reset();
    ASSERT_EQ(fps.history_count(), 0);
    ASSERT_EQ(fps.current_fps(), 0.0);
    return true;
}

TEST(performance_fps_counter_percentiles_use_shared_statistics) {
    FPSCounter fps;
    fps.update(10.0);
    fps.update(20.0);
    fps.update(30.0);
    fps.update(40.0);

    ASSERT_NEAR(fps.average_fps(), 40.0, 1e-9);
    ASSERT_NEAR(fps.max_fps(), 100.0, 1e-9);
    ASSERT_NEAR(fps.min_fps(), 25.0, 1e-9);
    ASSERT_NEAR(fps.percentile_95(), 1000.0 / 38.5, 1e-9);
    ASSERT_NEAR(fps.percentile_99(), 1000.0 / 39.7, 1e-9);
    return true;
}

TEST(performance_memory_tracker_basic) {
    MemoryTracker tracker;

    int dummy1, dummy2;
    tracker.track_alloc(&dummy1, 1024, "texture");
    tracker.track_alloc(&dummy2, 2048, "audio");

    ASSERT_EQ(tracker.current_usage(), 3072);
    ASSERT_EQ(tracker.peak_usage(), 3072);

    auto& tags = tracker.per_tag_usage();
    ASSERT_EQ(tags.at("texture"), 1024);
    ASSERT_EQ(tags.at("audio"), 2048);

    tracker.track_free(&dummy1);
    ASSERT_EQ(tracker.current_usage(), 2048);
    ASSERT_EQ(tracker.peak_usage(), 3072);

    auto leaks = tracker.detect_leaks();
    ASSERT_EQ(leaks.size(), static_cast<size_t>(1));
    ASSERT_EQ(leaks[0].tag, std::string("audio"));

    tracker.reset();
    ASSERT_EQ(tracker.current_usage(), 0);
    return true;
}

TEST(performance_cpu_profiler_tracks_nested_sections) {
    CPUProfiler profiler;

    profiler.begin_section("render");
    sleep_ms(5);
    profiler.begin_section("shader");
    sleep_ms(3);
    profiler.end_section("shader");
    profiler.end_section("render");

    auto& sections = profiler.sections();
    ASSERT_EQ(sections.count("render"), static_cast<size_t>(1));
    ASSERT_EQ(sections.count("shader"), static_cast<size_t>(1));
    ASSERT_EQ(sections.at("render").call_count, 1);
    ASSERT_EQ(sections.at("shader").call_count, 1);
    ASSERT_EQ(sections.at("shader").parent, std::string("render"));
    ASSERT_TRUE(sections.at("render").total_ms >= 3.0);

    auto hot = profiler.get_hot_path();
    ASSERT_TRUE(!hot.empty());
    ASSERT_EQ(hot[0], std::string("render"));

    profiler.reset_stats();
    ASSERT_TRUE(profiler.sections().empty());
    return true;
}

TEST(performance_node_profiler_orders_hot_nodes) {
    NodeProfiler profiler;

    profiler.record(1, "ColorCorrect", 5.0, 1024);
    profiler.record(2, "Blur", 12.0, 2048);
    profiler.record(3, "Transform", 3.0, 512);
    profiler.record_cache_hit(1);
    profiler.record_cache_miss(2);

    auto hottest = profiler.get_hottest_nodes(2);
    ASSERT_EQ(hottest.size(), static_cast<size_t>(2));
    ASSERT_EQ(hottest[0].node_name, std::string("Blur"));
    ASSERT_EQ(hottest[1].node_name, std::string("ColorCorrect"));

    auto heatmap = profiler.generate_heatmap_data();
    ASSERT_EQ(heatmap.size(), static_cast<size_t>(3));
    bool found_blur = false;
    for (auto& e : heatmap) {
        if (e.node_name == "Blur") {
            ASSERT_TRUE(std::abs(e.intensity - 1.0) < 0.01);
            found_blur = true;
        }
    }
    ASSERT_TRUE(found_blur);

    profiler.reset();
    ASSERT_TRUE(profiler.get_hottest_nodes(10).empty());
    return true;
}

TEST(performance_log_summary_and_clear) {
    PerformanceLog log;

    for (i64 i = 0; i < 10; ++i) {
        FrameStats fs;
        fs.frame_number = i;
        fs.total_ms = 16.0 + static_cast<f64>(i) * 0.5;
        fs.decode_ms = 2.0;
        fs.effects_ms = 5.0;
        fs.render_ms = 8.0;
        log.log_frame(fs);
    }

    ASSERT_EQ(log.frames().size(), static_cast<size_t>(10));

    auto summary = log.summary();
    ASSERT_TRUE(!summary.empty());
    ASSERT_TRUE(summary.find("Frames: 10") != std::string::npos);

    log.clear();
    ASSERT_TRUE(log.frames().empty());
    return true;
}

TEST(performance_monitor_frame_signal_and_sampling) {
    PerformanceMonitor monitor;

    bool signal_received = false;
    i64 completed_frame = -1;
    f64 completed_total_ms = 0.0;
    monitor.on_frame_complete.connect([&](const FrameStats& stats) {
        signal_received = true;
        completed_frame = stats.frame_number;
        completed_total_ms = stats.total_ms;
    });

    monitor.begin_frame();
    sleep_ms(5);
    monitor.end_frame();

    ASSERT_TRUE(signal_received);
    ASSERT_EQ(completed_frame, 0);
    ASSERT_TRUE(completed_total_ms > 0.0);
    ASSERT_EQ(monitor.fps_counter().history_count(), 1);
    ASSERT_EQ(monitor.perf_log().frames().size(), static_cast<size_t>(1));

    monitor.set_enabled(false);
    signal_received = false;
    monitor.begin_frame();
    monitor.end_frame();
    ASSERT_TRUE(!signal_received);

    monitor.set_enabled(true);
    monitor.set_sampling_rate(3);
    ASSERT_EQ(monitor.sampling_rate(), 3);
    return true;
}

TEST(performance_signal_connect_disconnect) {
    Signal<int, float> sig;
    int received_i = 0;
    float received_f = 0.0f;

    auto id = sig.connect([&](int i, float f) {
        received_i = i;
        received_f = f;
    });

    sig.emit(42, 3.14f);
    ASSERT_EQ(received_i, 42);
    ASSERT_TRUE(std::abs(received_f - 3.14f) < 0.01f);

    sig.disconnect(id);
    sig.emit(99, 1.0f);
    ASSERT_EQ(received_i, 42);
    return true;
}

TEST(performance_scoped_timer_elapsed) {
    {
        ScopedTimer timer("test_scope");
        sleep_ms(5);
        ASSERT_TRUE(timer.elapsed_ms() >= 3.0);
    }
    return true;
}
