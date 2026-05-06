/**
 * hala_benchmark.hpp - Performance Benchmark Framework for HaLa
 *
 * Features:
 * - Micro-benchmarking
 * - High-precision timing
 * - Memory usage statistics
 * - Cache performance analysis
 * - Benchmark result comparison
 */
#ifndef HALA_BENCHMARK_HPP
#define HALA_BENCHMARK_HPP

#include <iostream>
#include <vector>
#include <string>
#include <functional>
#include <chrono>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <iomanip>
#include <map>

#ifdef __linux__
#include <sys/resource.h>
#endif

namespace hala {
namespace benchmark {

// Benchmark statistics
struct BenchmarkStats {
    double min_time_ns;
    double max_time_ns;
    double mean_time_ns;
    double median_time_ns;
    double stddev_time_ns;
    size_t iterations;
    size_t warmup_iterations;

    // Memory statistics
    size_t peak_memory_bytes;
    size_t allocated_bytes;

    // Cache statistics (if available)
    uint64_t cache_misses;
    uint64_t cache_references;
    double cache_miss_rate;

    BenchmarkStats()
        : min_time_ns(0), max_time_ns(0), mean_time_ns(0),
          median_time_ns(0), stddev_time_ns(0),
          iterations(0), warmup_iterations(0),
          peak_memory_bytes(0), allocated_bytes(0),
          cache_misses(0), cache_references(0), cache_miss_rate(0.0) {}
};

// Benchmark result
struct BenchmarkResult {
    std::string name;
    BenchmarkStats stats;
    std::vector<double> timings_ns;
    bool success;
    std::string error_message;

    BenchmarkResult() : success(true) {}
};

// High-precision timer
class Timer {
public:
    using Clock = std::chrono::high_resolution_clock;
    using TimePoint = Clock::time_point;

    Timer() : running_(false) {}

    void Start() {
        start_ = Clock::now();
        running_ = true;
    }

    void Stop() {
        end_ = Clock::now();
        running_ = false;
    }

    double ElapsedNanoseconds() const {
        if (running_) {
            auto now = Clock::now();
            return std::chrono::duration<double, std::nano>(now - start_).count();
        }
        return std::chrono::duration<double, std::nano>(end_ - start_).count();
    }

    double ElapsedMicroseconds() const {
        return ElapsedNanoseconds() / 1000.0;
    }

    double ElapsedMilliseconds() const {
        return ElapsedNanoseconds() / 1000000.0;
    }

    double ElapsedSeconds() const {
        return ElapsedNanoseconds() / 1000000000.0;
    }

private:
    TimePoint start_;
    TimePoint end_;
    bool running_;
};

// Memory tracker
class MemoryTracker {
public:
    struct MemorySnapshot {
        size_t rss_bytes;      // Resident Set Size
        size_t vm_bytes;       // Virtual Memory
        size_t peak_rss_bytes; // Peak RSS
    };

    static MemorySnapshot GetCurrentMemory() {
        MemorySnapshot snapshot = {0, 0, 0};
#ifdef __linux__
        struct rusage usage;
        if (getrusage(RUSAGE_SELF, &usage) == 0) {
            snapshot.rss_bytes = usage.ru_maxrss * 1024; // Convert KB to bytes
            snapshot.peak_rss_bytes = usage.ru_maxrss * 1024;
        }
#endif
        return snapshot;
    }

    static std::string FormatBytes(size_t bytes) {
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        int unit_index = 0;
        double size = static_cast<double>(bytes);

        while (size >= 1024.0 && unit_index < 4) {
            size /= 1024.0;
            unit_index++;
        }

        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << size << " " << units[unit_index];
        return oss.str();
    }
};

// Benchmark configuration
struct BenchmarkConfig {
    size_t min_iterations;
    size_t max_iterations;
    size_t warmup_iterations;
    double min_time_seconds;
    bool track_memory;
    bool track_cache;

    BenchmarkConfig()
        : min_iterations(10),
          max_iterations(1000000),
          warmup_iterations(3),
          min_time_seconds(0.5),
          track_memory(true),
          track_cache(false) {}
};

// Benchmark runner
class BenchmarkRunner {
public:
    using BenchmarkFunc = std::function<void()>;

    BenchmarkRunner() : config_() {}

    void SetConfig(const BenchmarkConfig& config) {
        config_ = config;
    }

    BenchmarkResult Run(const std::string& name, BenchmarkFunc func) {
        BenchmarkResult result;
        result.name = name;

        try {
            // Warmup phase
            for (size_t i = 0; i < config_.warmup_iterations; ++i) {
                func();
            }

            // Memory snapshot before
            auto mem_before = MemoryTracker::GetCurrentMemory();

            // Benchmark phase
            std::vector<double> timings;
            Timer total_timer;
            total_timer.Start();

            size_t iterations = 0;
            while (iterations < config_.min_iterations ||
                   (total_timer.ElapsedSeconds() < config_.min_time_seconds &&
                    iterations < config_.max_iterations)) {

                Timer iter_timer;
                iter_timer.Start();
                func();
                iter_timer.Stop();

                timings.push_back(iter_timer.ElapsedNanoseconds());
                iterations++;
            }

            total_timer.Stop();

            // Memory snapshot after
            auto mem_after = MemoryTracker::GetCurrentMemory();

            // Calculate statistics
            result.timings_ns = timings;
            result.stats = CalculateStats(timings);
            result.stats.warmup_iterations = config_.warmup_iterations;

            if (config_.track_memory) {
                result.stats.peak_memory_bytes = mem_after.peak_rss_bytes;
                result.stats.allocated_bytes =
                    (mem_after.rss_bytes > mem_before.rss_bytes) ?
                    (mem_after.rss_bytes - mem_before.rss_bytes) : 0;
            }

            result.success = true;

        } catch (const std::exception& e) {
            result.success = false;
            result.error_message = e.what();
        } catch (...) {
            result.success = false;
            result.error_message = "Unknown exception";
        }

        return result;
    }

    void PrintResult(const BenchmarkResult& result) const {
        std::cout << "\n";
        std::cout << "Benchmark: " << result.name << "\n";
        std::cout << std::string(60, '-') << "\n";

        if (!result.success) {
            std::cout << "\033[31mFAILED: " << result.error_message << "\033[0m\n";
            return;
        }

        const auto& stats = result.stats;

        std::cout << "Iterations:  " << stats.iterations
                  << " (warmup: " << stats.warmup_iterations << ")\n";
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "Mean:        " << FormatTime(stats.mean_time_ns) << "\n";
        std::cout << "Median:      " << FormatTime(stats.median_time_ns) << "\n";
        std::cout << "Min:         " << FormatTime(stats.min_time_ns) << "\n";
        std::cout << "Max:         " << FormatTime(stats.max_time_ns) << "\n";
        std::cout << "Std Dev:     " << FormatTime(stats.stddev_time_ns) << "\n";

        if (config_.track_memory && stats.allocated_bytes > 0) {
            std::cout << "\nMemory:\n";
            std::cout << "Allocated:   " << MemoryTracker::FormatBytes(stats.allocated_bytes) << "\n";
            std::cout << "Peak:        " << MemoryTracker::FormatBytes(stats.peak_memory_bytes) << "\n";
        }

        if (config_.track_cache && stats.cache_references > 0) {
            std::cout << "\nCache:\n";
            std::cout << "References:  " << stats.cache_references << "\n";
            std::cout << "Misses:      " << stats.cache_misses << "\n";
            std::cout << "Miss Rate:   " << std::setprecision(2)
                      << (stats.cache_miss_rate * 100.0) << "%\n";
        }

        std::cout << std::string(60, '-') << "\n";
    }

    void CompareResults(const BenchmarkResult& baseline,
                       const BenchmarkResult& current) const {
        std::cout << "\n";
        std::cout << "Comparison: " << baseline.name << " vs " << current.name << "\n";
        std::cout << std::string(60, '=') << "\n";

        if (!baseline.success || !current.success) {
            std::cout << "Cannot compare: one or both benchmarks failed\n";
            return;
        }

        double speedup = baseline.stats.mean_time_ns / current.stats.mean_time_ns;
        double percent_change = ((current.stats.mean_time_ns - baseline.stats.mean_time_ns)
                                / baseline.stats.mean_time_ns) * 100.0;

        std::cout << std::fixed << std::setprecision(2);
        std::cout << "Baseline:    " << FormatTime(baseline.stats.mean_time_ns) << "\n";
        std::cout << "Current:     " << FormatTime(current.stats.mean_time_ns) << "\n";
        std::cout << "Speedup:     " << speedup << "x\n";

        if (percent_change < 0) {
            std::cout << "Change:      \033[32m" << percent_change << "%\033[0m (faster)\n";
        } else if (percent_change > 0) {
            std::cout << "Change:      \033[31m+" << percent_change << "%\033[0m (slower)\n";
        } else {
            std::cout << "Change:      0.00% (same)\n";
        }

        std::cout << std::string(60, '=') << "\n";
    }

private:
    BenchmarkStats CalculateStats(const std::vector<double>& timings) const {
        BenchmarkStats stats;
        stats.iterations = timings.size();

        if (timings.empty()) {
            return stats;
        }

        // Min and max
        stats.min_time_ns = *std::min_element(timings.begin(), timings.end());
        stats.max_time_ns = *std::max_element(timings.begin(), timings.end());

        // Mean
        double sum = std::accumulate(timings.begin(), timings.end(), 0.0);
        stats.mean_time_ns = sum / timings.size();

        // Median
        std::vector<double> sorted_timings = timings;
        std::sort(sorted_timings.begin(), sorted_timings.end());
        size_t mid = sorted_timings.size() / 2;
        if (sorted_timings.size() % 2 == 0) {
            stats.median_time_ns = (sorted_timings[mid - 1] + sorted_timings[mid]) / 2.0;
        } else {
            stats.median_time_ns = sorted_timings[mid];
        }

        // Standard deviation
        double variance = 0.0;
        for (double t : timings) {
            double diff = t - stats.mean_time_ns;
            variance += diff * diff;
        }
        variance /= timings.size();
        stats.stddev_time_ns = std::sqrt(variance);

        return stats;
    }

    std::string FormatTime(double nanoseconds) const {
        if (nanoseconds < 1000.0) {
            return std::to_string(static_cast<int>(nanoseconds)) + " ns";
        } else if (nanoseconds < 1000000.0) {
            return std::to_string(nanoseconds / 1000.0) + " μs";
        } else if (nanoseconds < 1000000000.0) {
            return std::to_string(nanoseconds / 1000000.0) + " ms";
        } else {
            return std::to_string(nanoseconds / 1000000000.0) + " s";
        }
    }

    BenchmarkConfig config_;
};

// Benchmark registry
class BenchmarkRegistry {
public:
    using BenchmarkFunc = std::function<void()>;

    struct BenchmarkInfo {
        std::string name;
        BenchmarkFunc func;
    };

    static BenchmarkRegistry& Instance() {
        static BenchmarkRegistry instance;
        return instance;
    }

    void Register(const std::string& name, BenchmarkFunc func) {
        BenchmarkInfo info;
        info.name = name;
        info.func = func;
        benchmarks_.push_back(info);
    }

    const std::vector<BenchmarkInfo>& GetBenchmarks() const {
        return benchmarks_;
    }

private:
    BenchmarkRegistry() = default;
    std::vector<BenchmarkInfo> benchmarks_;
};

} // namespace benchmark
} // namespace hala

// Benchmark definition macro
#define BENCHMARK(name) \
    static void benchmark_##name(); \
    namespace { \
    struct benchmark_##name##_registrar { \
        benchmark_##name##_registrar() { \
            hala::benchmark::BenchmarkRegistry::Instance().Register( \
                #name, benchmark_##name); \
        } \
    }; \
    static benchmark_##name##_registrar benchmark_##name##_registrar_instance; \
    } \
    static void benchmark_##name()

// Run all benchmarks
#define RUN_ALL_BENCHMARKS() \
    do { \
        hala::benchmark::BenchmarkRunner runner; \
        auto& registry = hala::benchmark::BenchmarkRegistry::Instance(); \
        std::cout << "\n========================================\n"; \
        std::cout << "  HaLa Benchmark Suite\n"; \
        std::cout << "========================================\n"; \
        for (const auto& info : registry.GetBenchmarks()) { \
            auto result = runner.Run(info.name, info.func); \
            runner.PrintResult(result); \
        } \
        std::cout << "\n"; \
    } while(0)

#endif // HALA_BENCHMARK_HPP
