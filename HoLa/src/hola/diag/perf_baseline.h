// hola/diag/perf_baseline.h - Performance baseline and regression detection
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>

namespace hola::diag {

// A performance benchmark result
struct BenchmarkResult {
    std::string name;
    f64 duration_ms = 0;
    f64 throughput = 0;     // operations per second
    i64 memory_bytes = 0;
    std::string unit;       // "fps", "MB/s", "ms", etc.
};

// Performance baseline for regression detection
class PerfBaseline {
public:
    // Record a benchmark result
    void record(BenchmarkResult result);

    // Compare against a saved baseline
    struct Comparison {
        std::string name;
        f64 baseline_value = 0;
        f64 current_value = 0;
        f64 change_percent = 0;
        bool is_regression = false;     // > threshold worse
        bool is_improvement = false;    // > threshold better
    };

    std::vector<Comparison> compare_with(const PerfBaseline& baseline, f64 threshold_percent = 10.0) const;

    // Save/load baseline
    Result<void> save(std::string_view path) const;
    static Result<PerfBaseline> load(std::string_view path);

    const std::vector<BenchmarkResult>& results() const { return results_; }
    void clear();

private:
    std::vector<BenchmarkResult> results_;
};

// Run a simple benchmark (times a function N iterations)
BenchmarkResult run_benchmark(std::string_view name, std::function<void()> func, i32 iterations = 100, std::string_view unit = "ms");

} // namespace hola::diag
