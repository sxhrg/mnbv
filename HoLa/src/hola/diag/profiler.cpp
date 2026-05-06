// hola/diag/profiler.cpp - Performance analysis and reporting implementation
#include "hola/diag/profiler.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <cmath>

namespace hola::diag {

// ============================================================================
// ProfileReport
// ============================================================================

void ProfileReport::sort_by_total() {
    std::sort(functions.begin(), functions.end(),
        [](const FunctionProfile& a, const FunctionProfile& b) {
            return a.total_ms > b.total_ms;
        });
}

void ProfileReport::sort_by_self() {
    std::sort(functions.begin(), functions.end(),
        [](const FunctionProfile& a, const FunctionProfile& b) {
            return a.self_ms > b.self_ms;
        });
}

void ProfileReport::sort_by_calls() {
    std::sort(functions.begin(), functions.end(),
        [](const FunctionProfile& a, const FunctionProfile& b) {
            return a.call_count > b.call_count;
        });
}

std::vector<ProfileReport::FunctionProfile> ProfileReport::top_n(i32 n) const {
    std::vector<FunctionProfile> sorted = functions;
    std::sort(sorted.begin(), sorted.end(),
        [](const FunctionProfile& a, const FunctionProfile& b) {
            return a.total_ms > b.total_ms;
        });
    if (static_cast<i32>(sorted.size()) > n) {
        sorted.resize(static_cast<size_t>(n));
    }
    return sorted;
}

std::string ProfileReport::to_text() const {
    std::ostringstream ss;
    ss << "=== Profile Report ===\n";
    ss << "Generated: " << generated_at << "\n";
    ss << std::fixed << std::setprecision(3);
    ss << "Total time: " << total_time_ms << " ms\n";
    ss << "Total spans: " << total_spans << "\n";
    ss << "\n";

    ss << std::left << std::setw(30) << "Function"
       << std::right << std::setw(10) << "Calls"
       << std::setw(12) << "Total(ms)"
       << std::setw(12) << "Self(ms)"
       << std::setw(10) << "Avg(ms)"
       << std::setw(10) << "Min(ms)"
       << std::setw(10) << "Max(ms)"
       << std::setw(8) << "%"
       << "\n";
    ss << std::string(102, '-') << "\n";

    for (const auto& fp : functions) {
        std::string display_name = fp.name;
        if (display_name.size() > 29) {
            display_name = display_name.substr(0, 26) + "...";
        }
        ss << std::left << std::setw(30) << display_name
           << std::right << std::setw(10) << fp.call_count
           << std::setw(12) << fp.total_ms
           << std::setw(12) << fp.self_ms
           << std::setw(10) << fp.avg_ms
           << std::setw(10) << fp.min_ms
           << std::setw(10) << fp.max_ms
           << std::setw(7) << fp.percent_of_total << "%"
           << "\n";
    }

    ss << "======================\n";
    return ss.str();
}

std::string ProfileReport::to_json() const {
    JsonWriter jw;
    jw.begin_object();
    jw.write("generated_at", generated_at);
    jw.write("total_time_ms", total_time_ms);
    jw.write("total_spans", total_spans);

    jw.key("functions");
    jw.begin_array();
    for (const auto& fp : functions) {
        jw.begin_object();
        jw.write("name", fp.name);
        jw.write("category", fp.category);
        jw.write("call_count", fp.call_count);
        jw.write("total_ms", fp.total_ms);
        jw.write("self_ms", fp.self_ms);
        jw.write("avg_ms", fp.avg_ms);
        jw.write("min_ms", fp.min_ms);
        jw.write("max_ms", fp.max_ms);
        jw.write("percent_of_total", fp.percent_of_total);

        jw.key("callers");
        jw.begin_array();
        for (const auto& c : fp.callers) {
            jw.value_string(c);
        }
        jw.end_array();

        jw.key("callees");
        jw.begin_array();
        for (const auto& c : fp.callees) {
            jw.value_string(c);
        }
        jw.end_array();

        jw.end_object();
    }
    jw.end_array();

    jw.end_object();
    return jw.to_string();
}

Result<void> ProfileReport::save(std::string_view path) const {
    std::ofstream out(std::string(path), std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open file for profile report: " + std::string(path), "diag");
    }
    out << to_json();
    if (!out.good()) {
        return Status::io_error("Failed to write profile report: " + std::string(path), "diag");
    }
    return Result<void>{};
}

// ============================================================================
// build_profile_report (from spans)
// ============================================================================

ProfileReport build_profile_report(const std::vector<TraceSpan>& spans) {
    ProfileReport report;
    report.total_spans = static_cast<i64>(spans.size());

    // Generate timestamp
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::ostringstream ts;
    ts << std::put_time(std::gmtime(&time_t_now), "%Y-%m-%dT%H:%M:%SZ");
    report.generated_at = ts.str();

    if (spans.empty()) return report;

    // Aggregate by function name
    struct Aggregate {
        std::string category;
        i64 call_count = 0;
        f64 total_ns = 0;
        f64 min_ns = 1e18;
        f64 max_ns = 0;
        std::vector<f64> durations_ns;
    };
    std::unordered_map<std::string, Aggregate> agg;

    // Compute total time from the outermost spans (depth 0)
    f64 total_ns = 0;
    for (const auto& s : spans) {
        f64 dur = static_cast<f64>(s.end_ns - s.start_ns);
        auto& a = agg[s.name];
        a.category = s.category;
        a.call_count++;
        a.total_ns += dur;
        if (dur < a.min_ns) a.min_ns = dur;
        if (dur > a.max_ns) a.max_ns = dur;
        a.durations_ns.push_back(dur);

        if (s.depth == 0) {
            total_ns += dur;
        }
    }

    // If no depth-0 spans, use sum of all spans as fallback
    if (total_ns < 1e-9) {
        for (const auto& s : spans) {
            total_ns += static_cast<f64>(s.end_ns - s.start_ns);
        }
    }

    report.total_time_ms = total_ns / 1e6;

    // Build caller/callee relationships from depth adjacency
    // A span at depth N+1 that follows a span at depth N is considered a callee
    for (size_t i = 0; i < spans.size(); ++i) {
        const auto& current = spans[i];
        // Look backward for the nearest span with depth = current.depth - 1
        if (current.depth > 0) {
            for (size_t j = i; j > 0; --j) {
                const auto& candidate = spans[j - 1];
                if (candidate.depth == current.depth - 1) {
                    // candidate is a caller of current
                    auto& caller_agg = agg[candidate.name];
                    auto& callee_agg = agg[current.name];
                    (void)caller_agg;
                    (void)callee_agg;

                    // Record relationships (deduplicated later)
                    auto& caller_entry = agg[candidate.name];
                    (void)caller_entry;
                    break;
                }
            }
        }
    }

    // Compute self time: total - time spent in direct children
    // Build a simple parent-child map based on depth nesting
    std::unordered_map<std::string, f64> children_time;
    for (size_t i = 0; i < spans.size(); ++i) {
        const auto& current = spans[i];
        if (current.depth > 0) {
            // Find parent: nearest preceding span with depth-1
            for (size_t j = i; j > 0; --j) {
                const auto& candidate = spans[j - 1];
                if (candidate.depth == current.depth - 1) {
                    f64 child_dur = static_cast<f64>(current.end_ns - current.start_ns);
                    children_time[candidate.name] += child_dur;

                    // Track caller/callee
                    auto& parent_agg = agg[candidate.name];
                    auto& child_agg = agg[current.name];
                    // Add callee to parent if not already present
                    if (std::find(parent_agg.durations_ns.end(), parent_agg.durations_ns.end(),
                                  0) == parent_agg.durations_ns.end()) {
                        // We'll build callers/callees in the profile below
                    }
                    (void)child_agg;
                    break;
                }
            }
        }
    }

    // Build caller/callee sets
    std::unordered_map<std::string, std::vector<std::string>> callers_map;
    std::unordered_map<std::string, std::vector<std::string>> callees_map;
    for (size_t i = 0; i < spans.size(); ++i) {
        const auto& current = spans[i];
        if (current.depth > 0) {
            for (size_t j = i; j > 0; --j) {
                const auto& candidate = spans[j - 1];
                if (candidate.depth == current.depth - 1) {
                    auto& callees = callees_map[candidate.name];
                    if (std::find(callees.begin(), callees.end(), current.name) == callees.end()) {
                        callees.push_back(current.name);
                    }
                    auto& callers = callers_map[current.name];
                    if (std::find(callers.begin(), callers.end(), candidate.name) == callers.end()) {
                        callers.push_back(candidate.name);
                    }
                    break;
                }
            }
        }
    }

    // Build function profiles
    for (auto& [name, a] : agg) {
        ProfileReport::FunctionProfile fp;
        fp.name = name;
        fp.category = a.category;
        fp.call_count = a.call_count;
        fp.total_ms = a.total_ns / 1e6;

        f64 child_ns = children_time.count(name) ? children_time[name] : 0.0;
        fp.self_ms = (a.total_ns - child_ns) / 1e6;
        if (fp.self_ms < 0) fp.self_ms = 0;

        fp.avg_ms = fp.total_ms / static_cast<f64>(fp.call_count);
        fp.min_ms = a.min_ns / 1e6;
        fp.max_ms = a.max_ns / 1e6;

        if (report.total_time_ms > 1e-12) {
            fp.percent_of_total = (fp.total_ms / report.total_time_ms) * 100.0;
        }

        if (callees_map.count(name)) fp.callees = callees_map[name];
        if (callers_map.count(name)) fp.callers = callers_map[name];

        report.functions.push_back(std::move(fp));
    }

    // Sort by total time by default
    report.sort_by_total();

    return report;
}

ProfileReport build_profile_report() {
    return build_profile_report(TraceCollector::instance().spans());
}

// ============================================================================
// Flame graph
// ============================================================================

FlameNode build_flame_graph(const std::vector<TraceSpan>& spans) {
    FlameNode root;
    root.name = "root";

    if (spans.empty()) return root;

    // Build a tree from the flat span list using depth
    // Stack of (depth, node_pointer)
    struct StackEntry {
        i32 depth;
        FlameNode* node;
    };
    std::vector<StackEntry> stack;
    stack.push_back({-1, &root});

    for (const auto& s : spans) {
        f64 dur_ms = static_cast<f64>(s.end_ns - s.start_ns) / 1e6;

        // Pop stack until we find the parent (depth < current depth)
        while (stack.size() > 1 && stack.back().depth >= s.depth) {
            stack.pop_back();
        }

        FlameNode child;
        child.name = s.name;
        child.duration_ms = dur_ms;
        child.self_ms = dur_ms; // Will be adjusted below

        auto* parent = stack.back().node;
        parent->children.push_back(std::move(child));
        stack.push_back({s.depth, &parent->children.back()});
    }

    // Compute self_ms: duration - sum of children durations
    std::function<void(FlameNode&)> compute_self = [&](FlameNode& node) {
        f64 children_total = 0;
        for (auto& c : node.children) {
            compute_self(c);
            children_total += c.duration_ms;
        }
        node.self_ms = node.duration_ms - children_total;
        if (node.self_ms < 0) node.self_ms = 0;
    };
    compute_self(root);

    // Compute root duration as sum of top-level children
    f64 root_dur = 0;
    for (const auto& c : root.children) {
        root_dur += c.duration_ms;
    }
    root.duration_ms = root_dur;

    return root;
}

// ============================================================================
// Folded stacks export
// ============================================================================

std::string export_folded_stacks(const std::vector<TraceSpan>& spans) {
    if (spans.empty()) return {};

    std::ostringstream ss;

    // Build stack traces from depth information
    std::vector<std::string> current_stack;

    for (const auto& s : spans) {
        // Trim stack to current depth
        while (static_cast<i32>(current_stack.size()) > s.depth) {
            current_stack.pop_back();
        }
        current_stack.push_back(s.name);

        // Output the folded stack with duration in microseconds
        i64 dur_us = (s.end_ns - s.start_ns) / 1000;
        if (dur_us <= 0) dur_us = 1;

        for (size_t i = 0; i < current_stack.size(); ++i) {
            if (i > 0) ss << ";";
            ss << current_stack[i];
        }
        ss << " " << dur_us << "\n";
    }

    return ss.str();
}

} // namespace hola::diag
