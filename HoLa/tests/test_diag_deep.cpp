// tests/test_diag_deep.cpp - Tests for profiler, leak_detector, log_analyzer
#include "test_framework.h"
#include "hola/diag/profiler.h"
#include "hola/diag/leak_detector.h"
#include "hola/diag/log_analyzer.h"
#include "hola/diag/trace.h"

#include <string>
#include <vector>
#include <cstring>

using namespace hola;
using namespace hola::diag;

// ============================================================
// Helper: build synthetic trace spans
// ============================================================

static std::vector<TraceSpan> make_test_spans() {
    std::vector<TraceSpan> spans;

    // Simulate: root_op (depth 0, 0-100ms)
    //   child_a (depth 1, 0-60ms)
    //     grandchild (depth 2, 10-40ms)
    //   child_b (depth 1, 60-100ms)

    TraceSpan root;
    root.name = "root_op";
    root.category = "render";
    root.depth = 0;
    root.start_ns = 0;
    root.end_ns = 100'000'000; // 100ms
    root.thread_id = 1;
    spans.push_back(root);

    TraceSpan child_a;
    child_a.name = "child_a";
    child_a.category = "render";
    child_a.depth = 1;
    child_a.start_ns = 0;
    child_a.end_ns = 60'000'000; // 60ms
    child_a.thread_id = 1;
    spans.push_back(child_a);

    TraceSpan grandchild;
    grandchild.name = "grandchild";
    grandchild.category = "decode";
    grandchild.depth = 2;
    grandchild.start_ns = 10'000'000;
    grandchild.end_ns = 40'000'000; // 30ms
    grandchild.thread_id = 1;
    spans.push_back(grandchild);

    TraceSpan child_b;
    child_b.name = "child_b";
    child_b.category = "effects";
    child_b.depth = 1;
    child_b.start_ns = 60'000'000;
    child_b.end_ns = 100'000'000; // 40ms
    child_b.thread_id = 1;
    spans.push_back(child_b);

    return spans;
}

// ============================================================
// ProfileReport tests
// ============================================================

TEST(profile_build_from_spans) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    ASSERT_EQ(report.total_spans, 4);
    ASSERT_TRUE(report.total_time_ms > 0);
    ASSERT_TRUE(!report.generated_at.empty());
    ASSERT_TRUE(report.functions.size() == 4);
    return true;
}

TEST(profile_sort_by_total) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    report.sort_by_total();
    // root_op has the largest total time (100ms)
    ASSERT_TRUE(report.functions[0].name == "root_op");
    ASSERT_TRUE(report.functions[0].total_ms >= 99.0);
    return true;
}

TEST(profile_sort_by_self) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    report.sort_by_self();
    // child_b has 40ms self time (no children)
    // child_a has 60ms total but 30ms child => 30ms self
    // grandchild has 30ms self (no children)
    // root_op has 100ms total but 100ms children => 0ms self
    // So child_b (40ms) should be first
    ASSERT_TRUE(report.functions[0].name == "child_b");
    return true;
}

TEST(profile_sort_by_calls) {
    auto spans = make_test_spans();
    // Add a duplicate span to make one function have more calls
    auto extra = spans;
    TraceSpan dup;
    dup.name = "child_b";
    dup.category = "effects";
    dup.depth = 1;
    dup.start_ns = 200'000'000;
    dup.end_ns = 210'000'000;
    dup.thread_id = 1;
    extra.push_back(dup);

    auto report = build_profile_report(extra);
    report.sort_by_calls();
    // child_b now has 2 calls, all others have 1
    ASSERT_TRUE(report.functions[0].name == "child_b");
    ASSERT_EQ(report.functions[0].call_count, 2);
    return true;
}

TEST(profile_top_n) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    auto top2 = report.top_n(2);
    ASSERT_EQ(static_cast<i32>(top2.size()), 2);
    // Should be sorted by total_ms descending
    ASSERT_TRUE(top2[0].total_ms >= top2[1].total_ms);
    return true;
}

TEST(profile_to_text) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    std::string text = report.to_text();
    ASSERT_TRUE(text.find("Profile Report") != std::string::npos);
    ASSERT_TRUE(text.find("root_op") != std::string::npos);
    ASSERT_TRUE(text.find("child_a") != std::string::npos);
    ASSERT_TRUE(text.find("child_b") != std::string::npos);
    ASSERT_TRUE(text.find("grandchild") != std::string::npos);
    return true;
}

TEST(profile_to_json) {
    auto spans = make_test_spans();
    auto report = build_profile_report(spans);

    std::string json = report.to_json();
    ASSERT_TRUE(json.find("generated_at") != std::string::npos);
    ASSERT_TRUE(json.find("total_time_ms") != std::string::npos);
    ASSERT_TRUE(json.find("functions") != std::string::npos);
    ASSERT_TRUE(json.find("root_op") != std::string::npos);
    ASSERT_TRUE(json.find("call_count") != std::string::npos);
    ASSERT_TRUE(json.find("self_ms") != std::string::npos);
    return true;
}

TEST(profile_empty_spans) {
    std::vector<TraceSpan> empty;
    auto report = build_profile_report(empty);
    ASSERT_EQ(report.total_spans, 0);
    ASSERT_TRUE(report.functions.empty());
    ASSERT_NEAR(report.total_time_ms, 0.0, 1e-9);
    return true;
}

TEST(profile_from_global_collector) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(true);

    { ScopedSpan s("profiled_func", "test"); }

    auto report = build_profile_report();
    ASSERT_TRUE(report.total_spans >= 1);

    bool found = false;
    for (const auto& fp : report.functions) {
        if (fp.name == "profiled_func") found = true;
    }
    ASSERT_TRUE(found);

    tc.set_enabled(false);
    tc.clear();
    return true;
}

// ============================================================
// FlameGraph tests
// ============================================================

TEST(flame_graph_build) {
    auto spans = make_test_spans();
    auto root = build_flame_graph(spans);

    ASSERT_TRUE(root.name == "root");
    ASSERT_TRUE(root.children.size() == 1); // root_op
    ASSERT_TRUE(root.children[0].name == "root_op");
    ASSERT_TRUE(root.children[0].children.size() == 2); // child_a, child_b
    ASSERT_TRUE(root.children[0].children[0].name == "child_a");
    ASSERT_TRUE(root.children[0].children[0].children.size() == 1); // grandchild
    ASSERT_TRUE(root.children[0].children[0].children[0].name == "grandchild");
    ASSERT_TRUE(root.children[0].children[1].name == "child_b");
    return true;
}

TEST(flame_graph_self_time) {
    auto spans = make_test_spans();
    auto root = build_flame_graph(spans);

    // child_b has no children, so self_ms == duration_ms
    auto& child_b = root.children[0].children[1];
    ASSERT_TRUE(child_b.name == "child_b");
    ASSERT_NEAR(child_b.self_ms, child_b.duration_ms, 1e-6);

    // child_a has grandchild (30ms), so self = 60 - 30 = 30ms
    auto& child_a = root.children[0].children[0];
    ASSERT_TRUE(child_a.name == "child_a");
    ASSERT_NEAR(child_a.self_ms, 30.0, 1e-3);

    return true;
}

TEST(flame_graph_empty) {
    std::vector<TraceSpan> empty;
    auto root = build_flame_graph(empty);
    ASSERT_TRUE(root.name == "root");
    ASSERT_TRUE(root.children.empty());
    return true;
}

TEST(folded_stacks_export) {
    auto spans = make_test_spans();
    std::string folded = export_folded_stacks(spans);

    ASSERT_TRUE(!folded.empty());
    // Should contain stack entries like "root_op 100000"
    ASSERT_TRUE(folded.find("root_op") != std::string::npos);
    // Nested: "root_op;child_a"
    ASSERT_TRUE(folded.find("root_op;child_a") != std::string::npos);
    // Deep nested: "root_op;child_a;grandchild"
    ASSERT_TRUE(folded.find("root_op;child_a;grandchild") != std::string::npos);
    // child_b: "root_op;child_b"
    ASSERT_TRUE(folded.find("root_op;child_b") != std::string::npos);
    return true;
}

TEST(folded_stacks_empty) {
    std::vector<TraceSpan> empty;
    std::string folded = export_folded_stacks(empty);
    ASSERT_TRUE(folded.empty());
    return true;
}

// ============================================================
// LeakDetector tests
// ============================================================

TEST(leak_detector_alloc_free_tracking) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    int dummy1 = 0;
    int dummy2 = 0;
    ld.on_alloc(&dummy1, 100, "test", "file.cpp:10");
    ld.on_alloc(&dummy2, 200, "test", "file.cpp:20");

    ASSERT_EQ(ld.allocation_count(), 2);
    ASSERT_EQ(ld.current_bytes(), 300);
    ASSERT_EQ(ld.total_allocated(), 300);

    auto allocs = ld.current_allocations();
    ASSERT_EQ(static_cast<i32>(allocs.size()), 2);

    ld.on_free(&dummy1);
    ASSERT_EQ(ld.current_bytes(), 200);
    ASSERT_EQ(ld.total_freed(), 100);

    allocs = ld.current_allocations();
    ASSERT_EQ(static_cast<i32>(allocs.size()), 1);
    ASSERT_TRUE(allocs[0].address == &dummy2);

    ld.on_free(&dummy2);
    ASSERT_EQ(ld.current_bytes(), 0);

    ld.set_enabled(false);
    ld.reset();
    return true;
}

TEST(leak_detector_generate_report) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    int a = 0, b = 0, c = 0;
    ld.on_alloc(&a, 64, "buf", "alloc.cpp:1");
    ld.on_alloc(&b, 128, "tex", "alloc.cpp:2");
    ld.on_alloc(&c, 256, "buf", "alloc.cpp:3");

    // Free only one
    ld.on_free(&b);

    auto report = ld.generate_report();
    ASSERT_EQ(report.leak_count, 2);
    ASSERT_EQ(report.total_leaked_bytes, 320); // 64 + 256

    std::string text = report.to_text();
    ASSERT_TRUE(text.find("Leak Report") != std::string::npos);
    ASSERT_TRUE(text.find("320") != std::string::npos);

    std::string json = report.to_json();
    ASSERT_TRUE(json.find("leak_count") != std::string::npos);
    ASSERT_TRUE(json.find("total_leaked_bytes") != std::string::npos);

    ld.set_enabled(false);
    ld.reset();
    return true;
}

TEST(leak_detector_stats) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    int a = 0, b = 0;
    ld.on_alloc(&a, 1000);
    ld.on_alloc(&b, 500);
    ASSERT_EQ(ld.peak_bytes(), 1500);

    ld.on_free(&a);
    ASSERT_EQ(ld.current_bytes(), 500);
    ASSERT_EQ(ld.peak_bytes(), 1500); // peak unchanged

    ld.on_free(&b);
    ASSERT_EQ(ld.current_bytes(), 0);
    ASSERT_EQ(ld.total_allocated(), 1500);
    ASSERT_EQ(ld.total_freed(), 1500);

    ld.set_enabled(false);
    ld.reset();
    return true;
}

TEST(leak_detector_allocations_by_tag) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    int a = 0, b = 0, c = 0;
    ld.on_alloc(&a, 100, "gpu");
    ld.on_alloc(&b, 200, "cpu");
    ld.on_alloc(&c, 300, "gpu");

    auto gpu_allocs = ld.allocations_by_tag("gpu");
    ASSERT_EQ(static_cast<i32>(gpu_allocs.size()), 2);

    auto cpu_allocs = ld.allocations_by_tag("cpu");
    ASSERT_EQ(static_cast<i32>(cpu_allocs.size()), 1);

    auto none_allocs = ld.allocations_by_tag("missing");
    ASSERT_TRUE(none_allocs.empty());

    ld.set_enabled(false);
    ld.reset();
    return true;
}

TEST(leak_detector_disabled_no_tracking) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(false);

    int a = 0;
    ld.on_alloc(&a, 100);
    ASSERT_EQ(ld.allocation_count(), 0);
    ASSERT_EQ(ld.current_bytes(), 0);

    ld.reset();
    return true;
}

TEST(leak_detector_reset) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    int a = 0;
    ld.on_alloc(&a, 512);
    ASSERT_EQ(ld.current_bytes(), 512);

    ld.reset();
    ASSERT_EQ(ld.current_bytes(), 0);
    ASSERT_EQ(ld.total_allocated(), 0);
    ASSERT_EQ(ld.total_freed(), 0);
    ASSERT_EQ(ld.peak_bytes(), 0);
    ASSERT_EQ(ld.allocation_count(), 0);
    ASSERT_TRUE(ld.current_allocations().empty());

    ld.set_enabled(false);
    return true;
}

TEST(leak_check_scope) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    // Pre-scope allocation
    int pre = 0;
    ld.on_alloc(&pre, 50, "pre");

    {
        LeakCheckScope scope("test_scope");

        int x = 0, y = 0;
        ld.on_alloc(&x, 100, "scoped");
        ld.on_alloc(&y, 200, "scoped");
        ld.on_free(&x); // free one

        auto rpt = scope.report();
        // y is still allocated within scope
        ASSERT_EQ(rpt.leak_count, 1);
        ASSERT_EQ(rpt.total_leaked_bytes, 200);
    }

    ld.set_enabled(false);
    ld.reset();
    return true;
}

TEST(leak_detector_suspicious_signal) {
    auto& ld = LeakDetector::instance();
    ld.reset();
    ld.set_enabled(true);

    bool signal_fired = false;
    auto conn = ld.on_suspicious_alloc.connect([&](AllocationInfo info) {
        signal_fired = true;
        ASSERT_TRUE(info.size > 100 * 1024 * 1024);
    });

    // Small allocation - should not fire
    int small = 0;
    ld.on_alloc(&small, 1024);
    ASSERT_TRUE(!signal_fired);

    // Large allocation (>100MB) - should fire
    int large = 0;
    ld.on_alloc(&large, 200 * 1024 * 1024);
    ASSERT_TRUE(signal_fired);

    ld.on_suspicious_alloc.disconnect(conn);
    ld.set_enabled(false);
    ld.reset();
    return true;
}

// ============================================================
// LogAnalyzer tests
// ============================================================

static const char* test_log_text =
    "[1000] [INFO] [core] Application started\n"
    "[1001] [DEBUG] [render] Frame 1 rendered\n"
    "[1002] [WARN] [memory] High memory usage detected\n"
    "[1003] [ERROR] [codec] Failed to decode frame 42\n"
    "[1004] [INFO] [core] Processing batch\n"
    "[1005] [ERROR] [codec] Failed to decode frame 42\n"
    "[1006] [ERROR] [io] Disk write failed\n"
    "[1007] [INFO] [render] Render complete\n"
    "[1008] [FATAL] [core] Unrecoverable error\n";

TEST(log_analyzer_parse) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto& entries = result.value();
    ASSERT_EQ(static_cast<i32>(entries.size()), 9);

    ASSERT_EQ(entries[0].timestamp, 1000);
    ASSERT_TRUE(entries[0].level == "INFO");
    ASSERT_TRUE(entries[0].category == "core");
    ASSERT_TRUE(entries[0].message == "Application started");
    ASSERT_EQ(entries[0].line_number, 1);

    ASSERT_EQ(entries[3].timestamp, 1003);
    ASSERT_TRUE(entries[3].level == "ERROR");
    ASSERT_TRUE(entries[3].category == "codec");
    return true;
}

TEST(log_analyzer_compute_stats) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto stats = analyzer.compute_stats(result.value());
    ASSERT_EQ(stats.total_entries, 9);
    ASSERT_EQ(stats.error_count, 3); // 2 ERROR + 1 FATAL
    ASSERT_EQ(stats.warning_count, 1);
    ASSERT_NEAR(stats.time_span_seconds, 8.0, 1e-9); // 1008 - 1000

    ASSERT_TRUE(stats.by_level.count("INFO") > 0);
    ASSERT_EQ(stats.by_level.at("INFO"), 3);
    ASSERT_EQ(stats.by_level.at("ERROR"), 2);
    ASSERT_EQ(stats.by_level.at("FATAL"), 1);

    ASSERT_TRUE(stats.first_error == "Failed to decode frame 42");
    ASSERT_TRUE(stats.last_error == "Unrecoverable error");
    return true;
}

TEST(log_analyzer_filter_by_level) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto errors = analyzer.filter_by_level(result.value(), "ERROR");
    ASSERT_EQ(static_cast<i32>(errors.size()), 2);
    for (const auto& e : errors) {
        ASSERT_TRUE(e.level == "ERROR");
    }

    auto infos = analyzer.filter_by_level(result.value(), "INFO");
    ASSERT_EQ(static_cast<i32>(infos.size()), 3);
    return true;
}

TEST(log_analyzer_filter_by_category) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto core_entries = analyzer.filter_by_category(result.value(), "core");
    ASSERT_EQ(static_cast<i32>(core_entries.size()), 3);

    auto codec_entries = analyzer.filter_by_category(result.value(), "codec");
    ASSERT_EQ(static_cast<i32>(codec_entries.size()), 2);
    return true;
}

TEST(log_analyzer_filter_by_pattern) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    // Substring match
    auto frame_entries = analyzer.filter_by_pattern(result.value(), "frame");
    // "Frame 1 rendered", "Failed to decode frame 42" x2
    ASSERT_TRUE(static_cast<i32>(frame_entries.size()) >= 1);

    // Regex match
    auto decode_entries = analyzer.filter_by_pattern(result.value(), "decode frame \\d+");
    ASSERT_EQ(static_cast<i32>(decode_entries.size()), 2);
    return true;
}

TEST(log_analyzer_filter_by_time_range) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto range = analyzer.filter_by_time_range(result.value(), 1002, 1005);
    ASSERT_EQ(static_cast<i32>(range.size()), 4); // timestamps 1002,1003,1004,1005
    return true;
}

TEST(log_analyzer_find_error_patterns) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    auto patterns = analyzer.find_error_patterns(result.value(), 2);
    // "Failed to decode frame 42" appears twice
    ASSERT_EQ(static_cast<i32>(patterns.size()), 1);
    ASSERT_TRUE(patterns[0].message_pattern == "Failed to decode frame 42");
    ASSERT_EQ(patterns[0].occurrence_count, 2);
    ASSERT_EQ(patterns[0].first_seen, 1003);
    ASSERT_EQ(patterns[0].last_seen, 1005);
    return true;
}

TEST(log_analyzer_generate_report) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse(test_log_text);
    ASSERT_TRUE(result.ok());

    std::string report = analyzer.generate_report(result.value());
    ASSERT_TRUE(report.find("Log Analysis Report") != std::string::npos);
    ASSERT_TRUE(report.find("Total entries: 9") != std::string::npos);
    ASSERT_TRUE(report.find("Errors: 3") != std::string::npos);
    ASSERT_TRUE(report.find("Warnings: 1") != std::string::npos);
    ASSERT_TRUE(report.find("Repeated error patterns") != std::string::npos);
    return true;
}

TEST(log_analyzer_empty_input) {
    LogAnalyzer analyzer;
    auto result = analyzer.parse("");
    ASSERT_TRUE(result.ok());
    ASSERT_TRUE(result.value().empty());

    auto stats = analyzer.compute_stats(result.value());
    ASSERT_EQ(stats.total_entries, 0);
    ASSERT_EQ(stats.error_count, 0);
    return true;
}

TEST(log_analyzer_malformed_lines) {
    LogAnalyzer analyzer;
    std::string bad_log =
        "this is not a log line\n"
        "[1000] [INFO] [core] Valid line\n"
        "another bad line\n"
        "[1001] [ERROR] [io] Also valid\n";

    auto result = analyzer.parse(bad_log);
    ASSERT_TRUE(result.ok());
    // Only 2 valid lines should be parsed
    ASSERT_EQ(static_cast<i32>(result.value().size()), 2);
    return true;
}
