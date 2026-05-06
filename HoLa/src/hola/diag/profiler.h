// hola/diag/profiler.h - Performance analysis and reporting
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/diag/metrics.h"
#include "hola/diag/trace.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace hola::diag {

// Performance analysis report
struct ProfileReport {
    struct FunctionProfile {
        std::string name;
        std::string category;
        i64 call_count = 0;
        f64 total_ms = 0;
        f64 self_ms = 0;        // excluding children
        f64 avg_ms = 0;
        f64 min_ms = 1e12;
        f64 max_ms = 0;
        f64 percent_of_total = 0;
        std::vector<std::string> callers;
        std::vector<std::string> callees;
    };

    std::vector<FunctionProfile> functions;
    f64 total_time_ms = 0;
    i64 total_spans = 0;
    std::string generated_at;

    // Sort by total time (hottest first)
    void sort_by_total();
    void sort_by_self();
    void sort_by_calls();

    // Get top N hottest functions
    std::vector<FunctionProfile> top_n(i32 n) const;

    // Generate text report
    std::string to_text() const;

    // Generate JSON report
    std::string to_json() const;

    // Save to file
    Result<void> save(std::string_view path) const;
};

// Build a profile report from collected trace spans
ProfileReport build_profile_report(const std::vector<TraceSpan>& spans);

// Build from the global TraceCollector
ProfileReport build_profile_report();

// Flame graph data (for visualization)
struct FlameNode {
    std::string name;
    f64 duration_ms = 0;
    f64 self_ms = 0;
    std::vector<FlameNode> children;
};

FlameNode build_flame_graph(const std::vector<TraceSpan>& spans);

// Export flame graph as folded stacks (for flamegraph.pl)
std::string export_folded_stacks(const std::vector<TraceSpan>& spans);

} // namespace hola::diag
