// tests/test_diag.cpp - Tests for hola::diag (trace, metrics, health)
#include "test_framework.h"
#include "hola/diag/trace.h"
#include "hola/diag/metrics.h"
#include "hola/diag/health.h"

#include <thread>
#include <filesystem>
#include <fstream>
#include <string>

using namespace hola;
using namespace hola::diag;

// ============================================================
// TraceCollector tests
// ============================================================

TEST(trace_collector_disabled_by_default) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    ASSERT_TRUE(!tc.is_enabled());
    ASSERT_TRUE(tc.spans().empty());
    return true;
}

TEST(trace_scoped_span_collects_when_enabled) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(true);

    {
        ScopedSpan span("test_op", "test");
        span.set_attribute("key1", "value1");
        // Simulate some work
        volatile int x = 0;
        for (int i = 0; i < 1000; ++i) x += i;
    }

    auto spans = tc.spans();
    ASSERT_TRUE(spans.size() == 1);
    ASSERT_TRUE(spans[0].name == "test_op");
    ASSERT_TRUE(spans[0].category == "test");
    ASSERT_TRUE(spans[0].end_ns >= spans[0].start_ns);
    ASSERT_TRUE(spans[0].attributes.size() == 1);
    ASSERT_TRUE(spans[0].attributes[0].first == "key1");
    ASSERT_TRUE(spans[0].attributes[0].second == "value1");

    tc.set_enabled(false);
    tc.clear();
    return true;
}

TEST(trace_collector_clear) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(true);

    { ScopedSpan span("a"); }
    { ScopedSpan span("b"); }
    ASSERT_TRUE(tc.spans().size() == 2);

    tc.clear();
    ASSERT_TRUE(tc.spans().empty());

    tc.set_enabled(false);
    return true;
}

TEST(trace_collector_max_spans_eviction) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(true);
    tc.set_max_spans(5);

    for (int i = 0; i < 10; ++i) {
        ScopedSpan span("span_" + std::to_string(i));
    }

    auto spans = tc.spans();
    ASSERT_TRUE(static_cast<i32>(spans.size()) == 5);
    // The oldest spans should have been evicted; the last span should be span_9
    ASSERT_TRUE(spans.back().name == "span_9");

    tc.set_max_spans(100000);
    tc.set_enabled(false);
    tc.clear();
    return true;
}

TEST(trace_export_chrome_trace) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(true);

    {
        ScopedSpan span("export_test", "io");
        span.set_attribute("file", "test.mov");
    }

    std::string path = "test_chrome_trace_output.json";
    auto result = tc.export_chrome_trace(path);
    ASSERT_TRUE(result.ok());

    // Verify file exists and contains expected content
    std::ifstream in(path);
    ASSERT_TRUE(in.is_open());
    std::string content((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
    in.close();

    ASSERT_TRUE(content.find("traceEvents") != std::string::npos);
    ASSERT_TRUE(content.find("export_test") != std::string::npos);
    ASSERT_TRUE(content.find("io") != std::string::npos);
    ASSERT_TRUE(content.find("\"ph\":\"X\"") != std::string::npos);

    std::filesystem::remove(path);
    tc.set_enabled(false);
    tc.clear();
    return true;
}

TEST(trace_disabled_does_not_collect) {
    auto& tc = TraceCollector::instance();
    tc.clear();
    tc.set_enabled(false);

    { ScopedSpan span("should_not_appear"); }

    ASSERT_TRUE(tc.spans().empty());
    return true;
}

// ============================================================
// Counter tests
// ============================================================

TEST(counter_increment_and_value) {
    Counter c("test_counter");
    ASSERT_EQ(c.value(), 0);
    c.increment();
    ASSERT_EQ(c.value(), 1);
    c.increment(5);
    ASSERT_EQ(c.value(), 6);
    return true;
}

TEST(counter_reset) {
    Counter c("test_counter");
    c.increment(42);
    ASSERT_EQ(c.value(), 42);
    c.reset();
    ASSERT_EQ(c.value(), 0);
    return true;
}

// ============================================================
// Gauge tests
// ============================================================

TEST(gauge_set_and_value) {
    Gauge g("test_gauge");
    ASSERT_NEAR(g.value(), 0.0, 1e-9);
    g.set(3.14);
    ASSERT_NEAR(g.value(), 3.14, 1e-9);
    return true;
}

TEST(gauge_increment_decrement) {
    Gauge g("test_gauge");
    g.set(10.0);
    g.increment(5.0);
    ASSERT_NEAR(g.value(), 15.0, 1e-9);
    g.decrement(3.0);
    ASSERT_NEAR(g.value(), 12.0, 1e-9);
    return true;
}

// ============================================================
// Histogram tests
// ============================================================

TEST(histogram_observe_stats) {
    Histogram h("test_hist", {10.0, 50.0, 100.0});
    h.observe(5.0);
    h.observe(25.0);
    h.observe(75.0);
    h.observe(150.0);

    ASSERT_EQ(h.count(), 4);
    ASSERT_NEAR(h.sum(), 255.0, 1e-9);
    ASSERT_NEAR(h.mean(), 63.75, 1e-9);
    ASSERT_NEAR(h.min(), 5.0, 1e-9);
    ASSERT_NEAR(h.max(), 150.0, 1e-9);
    return true;
}

TEST(histogram_buckets) {
    Histogram h("test_hist", {10.0, 50.0, 100.0});
    h.observe(5.0);   // bucket [..10]
    h.observe(8.0);   // bucket [..10]
    h.observe(25.0);  // bucket [..50]
    h.observe(75.0);  // bucket [..100]
    h.observe(150.0); // bucket [..+Inf]

    auto buckets = h.buckets();
    ASSERT_EQ(static_cast<i32>(buckets.size()), 4); // 3 boundaries + 1 inf
    ASSERT_EQ(buckets[0].count, 2);  // <=10
    ASSERT_EQ(buckets[1].count, 1);  // <=50
    ASSERT_EQ(buckets[2].count, 1);  // <=100
    ASSERT_EQ(buckets[3].count, 1);  // +Inf
    return true;
}

TEST(histogram_empty) {
    Histogram h("empty_hist");
    ASSERT_EQ(h.count(), 0);
    ASSERT_NEAR(h.sum(), 0.0, 1e-9);
    ASSERT_NEAR(h.mean(), 0.0, 1e-9);
    ASSERT_NEAR(h.min(), 0.0, 1e-9);
    ASSERT_NEAR(h.max(), 0.0, 1e-9);
    return true;
}

// ============================================================
// MetricsRegistry tests
// ============================================================

TEST(metrics_registry_counter_creation) {
    auto& reg = MetricsRegistry::instance();
    reg.clear();

    auto& c = reg.counter("requests");
    c.increment(10);
    ASSERT_EQ(c.value(), 10);

    // Same name returns same counter
    auto& c2 = reg.counter("requests");
    ASSERT_EQ(c2.value(), 10);

    auto names = reg.counter_names();
    ASSERT_EQ(static_cast<i32>(names.size()), 1);

    reg.clear();
    return true;
}

TEST(metrics_registry_gauge_creation) {
    auto& reg = MetricsRegistry::instance();
    reg.clear();

    auto& g = reg.gauge("temperature");
    g.set(36.6);
    ASSERT_NEAR(g.value(), 36.6, 1e-9);

    auto& g2 = reg.gauge("temperature");
    ASSERT_NEAR(g2.value(), 36.6, 1e-9);

    auto names = reg.gauge_names();
    ASSERT_EQ(static_cast<i32>(names.size()), 1);

    reg.clear();
    return true;
}

TEST(metrics_registry_histogram_creation) {
    auto& reg = MetricsRegistry::instance();
    reg.clear();

    auto& h = reg.histogram("latency", {1.0, 5.0, 10.0});
    h.observe(3.0);
    ASSERT_EQ(h.count(), 1);

    auto& h2 = reg.histogram("latency");
    ASSERT_EQ(h2.count(), 1);

    auto names = reg.histogram_names();
    ASSERT_EQ(static_cast<i32>(names.size()), 1);

    reg.clear();
    return true;
}

TEST(metrics_registry_export_json) {
    auto& reg = MetricsRegistry::instance();
    reg.clear();

    reg.counter("ops").increment(42);
    reg.gauge("mem").set(1024.0);
    reg.histogram("dur", {10.0}).observe(5.0);

    std::string path = "test_metrics_export.json";
    auto result = reg.export_json(path);
    ASSERT_TRUE(result.ok());

    std::ifstream in(path);
    ASSERT_TRUE(in.is_open());
    std::string content((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
    in.close();

    ASSERT_TRUE(content.find("counters") != std::string::npos);
    ASSERT_TRUE(content.find("gauges") != std::string::npos);
    ASSERT_TRUE(content.find("histograms") != std::string::npos);
    ASSERT_TRUE(content.find("ops") != std::string::npos);
    ASSERT_TRUE(content.find("mem") != std::string::npos);
    ASSERT_TRUE(content.find("dur") != std::string::npos);

    std::filesystem::remove(path);
    reg.clear();
    return true;
}

// ============================================================
// HealthChecker tests
// ============================================================

TEST(health_checker_register_and_run_all) {
    HealthChecker checker;
    ASSERT_EQ(checker.check_count(), 0);

    checker.register_check("test_ok", "test", []() {
        HealthCheck hc;
        hc.name = "test_ok";
        hc.category = "test";
        hc.status = HealthCheck::Status::Ok;
        hc.message = "All good";
        return hc;
    });

    checker.register_check("test_warn", "test", []() {
        HealthCheck hc;
        hc.name = "test_warn";
        hc.category = "test";
        hc.status = HealthCheck::Status::Warning;
        hc.message = "Something off";
        return hc;
    });

    checker.register_check("test_err", "other", []() {
        HealthCheck hc;
        hc.name = "test_err";
        hc.category = "other";
        hc.status = HealthCheck::Status::Error;
        hc.message = "Broken";
        return hc;
    });

    ASSERT_EQ(checker.check_count(), 3);

    auto report = checker.run_all();
    ASSERT_EQ(static_cast<i32>(report.checks.size()), 3);
    ASSERT_EQ(report.ok_count(), 1);
    ASSERT_EQ(report.warning_count(), 1);
    ASSERT_EQ(report.error_count(), 1);
    ASSERT_TRUE(report.timestamp > 0);

    return true;
}

TEST(health_checker_run_category) {
    HealthChecker checker;

    checker.register_check("a", "cat1", []() {
        HealthCheck hc;
        hc.name = "a";
        hc.category = "cat1";
        hc.status = HealthCheck::Status::Ok;
        return hc;
    });

    checker.register_check("b", "cat2", []() {
        HealthCheck hc;
        hc.name = "b";
        hc.category = "cat2";
        hc.status = HealthCheck::Status::Ok;
        return hc;
    });

    checker.register_check("c", "cat1", []() {
        HealthCheck hc;
        hc.name = "c";
        hc.category = "cat1";
        hc.status = HealthCheck::Status::Warning;
        return hc;
    });

    auto report = checker.run_category("cat1");
    ASSERT_EQ(static_cast<i32>(report.checks.size()), 2);
    ASSERT_EQ(report.ok_count(), 1);
    ASSERT_EQ(report.warning_count(), 1);

    return true;
}

TEST(health_check_cpu_count) {
    auto hc = HealthChecker::check_cpu_count();
    ASSERT_TRUE(hc.name == "cpu_count");
    ASSERT_TRUE(hc.category == "cpu");
    ASSERT_TRUE(hc.status == HealthCheck::Status::Ok);
    ASSERT_TRUE(hc.value >= 1.0);
    return true;
}

TEST(health_check_disk_space) {
    auto hc = HealthChecker::check_disk_space(".");
    ASSERT_TRUE(hc.name == "disk_space");
    ASSERT_TRUE(hc.category == "disk");
    // Should succeed on any valid path
    ASSERT_TRUE(hc.status != HealthCheck::Status::Unknown);
    ASSERT_TRUE(hc.value > 0.0);
    return true;
}

TEST(diagnostics_report_to_json) {
    DiagnosticsReport report;
    report.app_version = "1.0.0";
    report.os_info = "TestOS";
    report.timestamp = 1234567890;

    HealthCheck hc;
    hc.name = "test";
    hc.category = "unit";
    hc.status = HealthCheck::Status::Ok;
    hc.message = "passed";
    hc.value = 42.0;
    hc.unit = "items";
    report.checks.push_back(hc);

    std::string json = report.to_json();
    ASSERT_TRUE(json.find("1.0.0") != std::string::npos);
    ASSERT_TRUE(json.find("TestOS") != std::string::npos);
    ASSERT_TRUE(json.find("1234567890") != std::string::npos);
    ASSERT_TRUE(json.find("test") != std::string::npos);
    ASSERT_TRUE(json.find("ok") != std::string::npos);
    ASSERT_TRUE(json.find("passed") != std::string::npos);

    return true;
}
