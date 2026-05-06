// hola/diag/trace.cpp - Structured tracing implementation
#include "hola/diag/trace.h"
#include "hola/core/json_writer.h"

#include <fstream>
#include <thread>
#include <sstream>

namespace hola::diag {

// ============================================================
// ScopedSpan
// ============================================================

ScopedSpan::ScopedSpan(std::string name, std::string category) {
    span_.name = std::move(name);
    span_.category = std::move(category);
    auto now = std::chrono::steady_clock::now();
    span_.start_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count();

    // Get thread id
    std::ostringstream oss;
    oss << std::this_thread::get_id();
    span_.thread_id = static_cast<i32>(std::hash<std::string>{}(oss.str()) & 0x7FFFFFFF);

    TraceCollector::instance().begin_span(span_);
}

ScopedSpan::~ScopedSpan() {
    auto now = std::chrono::steady_clock::now();
    span_.end_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now.time_since_epoch()).count();
    TraceCollector::instance().end_span(span_);
}

void ScopedSpan::set_attribute(std::string key, std::string value) {
    span_.attributes.emplace_back(std::move(key), std::move(value));
}

// ============================================================
// TraceCollector
// ============================================================

TraceCollector& TraceCollector::instance() {
    static TraceCollector inst;
    return inst;
}

void TraceCollector::begin_span(TraceSpan& span) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_) return;
    span.depth = current_depth_;
    ++current_depth_;
}

void TraceCollector::end_span(TraceSpan& span) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_) return;
    if (current_depth_ > 0) --current_depth_;

    // Ring buffer eviction: remove oldest when at capacity
    if (static_cast<i32>(spans_.size()) >= max_spans_) {
        spans_.erase(spans_.begin());
    }
    spans_.push_back(span);
}

void TraceCollector::set_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    enabled_ = enabled;
    current_depth_ = 0;
}

bool TraceCollector::is_enabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return enabled_;
}

std::vector<TraceSpan> TraceCollector::spans() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return spans_;
}

Result<void> TraceCollector::export_chrome_trace(std::string_view path) const {
    std::lock_guard<std::mutex> lock(mutex_);

    JsonWriter jw;
    jw.begin_object();
    jw.key("traceEvents");
    jw.begin_array();

    for (auto& s : spans_) {
        jw.begin_object();
        jw.write("name", s.name);
        jw.write("cat", s.category);
        jw.write("ph", std::string_view("X"));
        // Chrome trace uses microseconds
        i64 ts_us = s.start_ns / 1000;
        i64 dur_us = (s.end_ns - s.start_ns) / 1000;
        jw.write("ts", ts_us);
        jw.write("dur", dur_us);
        jw.write("pid", static_cast<i64>(0));
        jw.write("tid", static_cast<i64>(s.thread_id));

        if (!s.attributes.empty()) {
            jw.key("args");
            jw.begin_object();
            for (auto& [k, v] : s.attributes) {
                jw.write(k, v);
            }
            jw.end_object();
        }

        jw.end_object();
    }

    jw.end_array();
    jw.end_object();

    std::ofstream out(std::string(path), std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open file for chrome trace export", "diag");
    }
    out << jw.to_string();
    out.close();

    return Result<void>{};
}

void TraceCollector::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    spans_.clear();
    current_depth_ = 0;
}

void TraceCollector::set_max_spans(i32 max) {
    std::lock_guard<std::mutex> lock(mutex_);
    max_spans_ = max;
    // Evict if already over limit
    while (static_cast<i32>(spans_.size()) > max_spans_) {
        spans_.erase(spans_.begin());
    }
}

} // namespace hola::diag
