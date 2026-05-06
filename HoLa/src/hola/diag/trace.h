// hola/diag/trace.h - Structured tracing and span tracking
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <chrono>
#include <mutex>
#include <functional>
#include <memory>

namespace hola::diag {

// A trace span represents a timed operation
struct TraceSpan {
    std::string name;
    std::string category;       // "render", "decode", "effects", etc.
    i64 start_ns = 0;          // nanoseconds since epoch
    i64 end_ns = 0;
    i32 thread_id = 0;
    i32 depth = 0;             // nesting depth
    std::vector<std::pair<std::string, std::string>> attributes; // key-value metadata
};

// RAII span guard
class ScopedSpan {
public:
    ScopedSpan(std::string name, std::string category = "general");
    ~ScopedSpan();

    void set_attribute(std::string key, std::string value);

    ScopedSpan(const ScopedSpan&) = delete;
    ScopedSpan& operator=(const ScopedSpan&) = delete;

private:
    TraceSpan span_;
};

// Global trace collector
class TraceCollector {
public:
    static TraceCollector& instance();

    void begin_span(TraceSpan& span);
    void end_span(TraceSpan& span);

    // Enable/disable collection
    void set_enabled(bool enabled);
    bool is_enabled() const;

    // Get collected spans
    std::vector<TraceSpan> spans() const;

    // Export to Chrome trace format (JSON)
    Result<void> export_chrome_trace(std::string_view path) const;

    // Clear all collected spans
    void clear();

    // Set max spans to keep (ring buffer behavior)
    void set_max_spans(i32 max);

private:
    TraceCollector() = default;
    mutable std::mutex mutex_;
    std::vector<TraceSpan> spans_;
    bool enabled_ = false;
    i32 max_spans_ = 100000;
    i32 current_depth_ = 0;
};

// Convenience macros
#define HOLA_TRACE_SPAN(name) ::hola::diag::ScopedSpan _hola_trace_##__LINE__(name)
#define HOLA_TRACE_SPAN_CAT(name, cat) ::hola::diag::ScopedSpan _hola_trace_##__LINE__(name, cat)

} // namespace hola::diag
