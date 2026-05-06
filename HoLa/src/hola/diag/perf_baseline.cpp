// hola/diag/perf_baseline.cpp - Performance baseline and regression detection
#include "hola/diag/perf_baseline.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/logger.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>

namespace hola::diag {

// ============================================================================
// PerfBaseline
// ============================================================================

void PerfBaseline::record(BenchmarkResult result) {
    results_.push_back(std::move(result));
}

std::vector<PerfBaseline::Comparison> PerfBaseline::compare_with(
    const PerfBaseline& baseline, f64 threshold_percent) const
{
    // Build a lookup from baseline results by name
    std::unordered_map<std::string, const BenchmarkResult*> baseline_map;
    for (const auto& br : baseline.results_) {
        baseline_map[br.name] = &br;
    }

    std::vector<Comparison> comparisons;
    for (const auto& current : results_) {
        auto it = baseline_map.find(current.name);
        if (it == baseline_map.end()) continue; // No baseline to compare

        const auto& base = *it->second;
        Comparison cmp;
        cmp.name = current.name;
        cmp.baseline_value = base.duration_ms;
        cmp.current_value = current.duration_ms;

        if (std::abs(base.duration_ms) > 1e-12) {
            cmp.change_percent = ((current.duration_ms - base.duration_ms) / base.duration_ms) * 100.0;
        } else {
            cmp.change_percent = 0.0;
        }

        // For duration: higher is worse (regression), lower is improvement
        cmp.is_regression = cmp.change_percent > threshold_percent;
        cmp.is_improvement = cmp.change_percent < -threshold_percent;

        comparisons.push_back(std::move(cmp));
    }

    return comparisons;
}

Result<void> PerfBaseline::save(std::string_view path) const {
    JsonWriter w;
    w.begin_object();
    w.key("benchmarks");
    w.begin_array();
    for (const auto& r : results_) {
        w.begin_object();
        w.write("name", r.name);
        w.write("duration_ms", r.duration_ms);
        w.write("throughput", r.throughput);
        w.write("memory_bytes", r.memory_bytes);
        w.write("unit", r.unit);
        w.end_object();
    }
    w.end_array();
    w.end_object();

    std::ofstream file(std::string(path), std::ios::out | std::ios::trunc);
    if (!file.is_open()) {
        return Status::io_error("Failed to open baseline file for writing: " + std::string(path), "diag");
    }
    file << w.to_string();
    if (!file.good()) {
        return Status::io_error("Failed to write baseline file: " + std::string(path), "diag");
    }
    return {};
}

Result<PerfBaseline> PerfBaseline::load(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::in);
    if (!file.is_open()) {
        return Status::io_error("Failed to open baseline file: " + std::string(path), "diag");
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    std::string json_str = ss.str();

    JsonReader r(json_str);
    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root of baseline", "diag");
    }

    PerfBaseline baseline;

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in baseline", "diag");
        }
        auto key = std::string(r.string_value());
        if (key == "benchmarks") {
            tok = r.next();
            if (tok != JsonReader::Token::ArrayBegin) {
                return Status::parse_error("Expected array for benchmarks", "diag");
            }
            while (true) {
                tok = r.next();
                if (tok == JsonReader::Token::ArrayEnd) break;
                if (tok != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("Expected object in benchmarks array", "diag");
                }

                BenchmarkResult br;
                while (true) {
                    tok = r.next();
                    if (tok == JsonReader::Token::ObjectEnd) break;
                    if (tok != JsonReader::Token::Key) {
                        return Status::parse_error("Expected key in benchmark entry", "diag");
                    }
                    auto bkey = std::string(r.string_value());
                    if (bkey == "name") {
                        r.next(); br.name = std::string(r.string_value());
                    } else if (bkey == "duration_ms") {
                        r.next(); br.duration_ms = r.number_value();
                    } else if (bkey == "throughput") {
                        r.next(); br.throughput = r.number_value();
                    } else if (bkey == "memory_bytes") {
                        r.next(); br.memory_bytes = r.integer_value();
                    } else if (bkey == "unit") {
                        r.next(); br.unit = std::string(r.string_value());
                    } else {
                        auto skip_res = r.skip_value();
                        if (!skip_res.ok()) return skip_res.error();
                    }
                }
                baseline.results_.push_back(std::move(br));
            }
        } else {
            auto skip_res = r.skip_value();
            if (!skip_res.ok()) return skip_res.error();
        }
    }

    return baseline;
}

void PerfBaseline::clear() {
    results_.clear();
}

// ============================================================================
// run_benchmark
// ============================================================================

BenchmarkResult run_benchmark(std::string_view name, std::function<void()> func,
                              i32 iterations, std::string_view unit)
{
    BenchmarkResult result;
    result.name = std::string(name);
    result.unit = std::string(unit);

    // Warmup: run once
    func();

    // Timed run
    auto start = std::chrono::high_resolution_clock::now();
    for (i32 i = 0; i < iterations; ++i) {
        func();
    }
    auto end = std::chrono::high_resolution_clock::now();

    auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    result.duration_ms = static_cast<f64>(elapsed.count()) / 1000.0;

    if (result.duration_ms > 1e-12) {
        result.throughput = static_cast<f64>(iterations) / (result.duration_ms / 1000.0);
    }

    HOLA_DEBUG("benchmark '%s': %.3f ms (%d iterations, %.1f ops/s)",
               result.name.c_str(), result.duration_ms, iterations, result.throughput);

    return result;
}

} // namespace hola::diag
