/**
 * hala_stress_test.hpp - Stress and Load Testing Framework
 *
 * Features:
 * - Large-scale data testing
 * - Long-running tests
 * - Memory leak detection
 * - Concurrent testing
 * - Resource monitoring
 */
#ifndef HALA_STRESS_TEST_HPP
#define HALA_STRESS_TEST_HPP

#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <condition_variable>

#ifdef __linux__
#include <sys/resource.h>
#endif

namespace hala {
namespace stress {

// Memory leak detector
class MemoryLeakDetector {
public:
    struct MemoryStats {
        size_t initial_rss;
        size_t final_rss;
        size_t peak_rss;
        size_t leaked_bytes;
        bool leak_detected;

        MemoryStats()
            : initial_rss(0), final_rss(0), peak_rss(0),
              leaked_bytes(0), leak_detected(false) {}
    };

    MemoryLeakDetector() {
        initial_stats_ = GetMemoryUsage();
    }

    ~MemoryLeakDetector() = default;

    void Reset() {
        initial_stats_ = GetMemoryUsage();
    }

    MemoryStats Check() {
        MemoryStats stats;
        stats.initial_rss = initial_stats_;
        stats.final_rss = GetMemoryUsage();
        stats.peak_rss = GetPeakMemoryUsage();

        // Consider it a leak if memory increased by more than 1MB
        const size_t leak_threshold = 1024 * 1024;
        if (stats.final_rss > stats.initial_rss + leak_threshold) {
            stats.leaked_bytes = stats.final_rss - stats.initial_rss;
            stats.leak_detected = true;
        }

        return stats;
    }

    static std::string FormatBytes(size_t bytes) {
        const char* units[] = {"B", "KB", "MB", "GB"};
        int unit = 0;
        double size = static_cast<double>(bytes);

        while (size >= 1024.0 && unit < 3) {
            size /= 1024.0;
            unit++;
        }

        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%.2f %s", size, units[unit]);
        return std::string(buffer);
    }

private:
    size_t GetMemoryUsage() {
#ifdef __linux__
        struct rusage usage;
        if (getrusage(RUSAGE_SELF, &usage) == 0) {
            return usage.ru_maxrss * 1024; // Convert KB to bytes
        }
#endif
        return 0;
    }

    size_t GetPeakMemoryUsage() {
#ifdef __linux__
        struct rusage usage;
        if (getrusage(RUSAGE_SELF, &usage) == 0) {
            return usage.ru_maxrss * 1024;
        }
#endif
        return 0;
    }

    size_t initial_stats_;
};

// Stress test configuration
struct StressTestConfig {
    size_t num_iterations;
    size_t num_threads;
    size_t data_size;
    double duration_seconds;
    bool check_memory_leaks;
    bool verbose;

    StressTestConfig()
        : num_iterations(1000),
          num_threads(1),
          data_size(1024),
          duration_seconds(0.0),
          check_memory_leaks(true),
          verbose(false) {}
};

// Stress test result
struct StressTestResult {
    std::string name;
    bool passed;
    size_t iterations_completed;
    size_t threads_used;
    double duration_seconds;
    size_t errors_count;
    std::vector<std::string> error_messages;
    MemoryLeakDetector::MemoryStats memory_stats;

    StressTestResult()
        : passed(false), iterations_completed(0), threads_used(0),
          duration_seconds(0.0), errors_count(0) {}
};

// Thread-safe error collector
class ErrorCollector {
public:
    void AddError(const std::string& error) {
        std::lock_guard<std::mutex> lock(mutex_);
        errors_.push_back(error);
    }

    std::vector<std::string> GetErrors() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return errors_;
    }

    size_t GetErrorCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return errors_.size();
    }

    void Clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        errors_.clear();
    }

private:
    mutable std::mutex mutex_;
    std::vector<std::string> errors_;
};

// Stress test runner
class StressTestRunner {
public:
    using TestFunc = std::function<void()>;

    StressTestRunner() : config_() {}

    void SetConfig(const StressTestConfig& config) {
        config_ = config;
    }

    StressTestResult RunIterations(const std::string& name, TestFunc func) {
        StressTestResult result;
        result.name = name;
        result.threads_used = 1;

        MemoryLeakDetector leak_detector;
        ErrorCollector errors;

        auto start_time = std::chrono::high_resolution_clock::now();

        try {
            for (size_t i = 0; i < config_.num_iterations; ++i) {
                if (config_.verbose && i % 100 == 0) {
                    std::cout << "  Iteration " << i << "/" << config_.num_iterations << "\r";
                    std::cout.flush();
                }

                try {
                    func();
                    result.iterations_completed++;
                } catch (const std::exception& e) {
                    errors.AddError(std::string("Iteration ") + std::to_string(i) +
                                  ": " + e.what());
                } catch (...) {
                    errors.AddError(std::string("Iteration ") + std::to_string(i) +
                                  ": Unknown exception");
                }
            }
        } catch (...) {
            errors.AddError("Fatal error during stress test");
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        result.duration_seconds = std::chrono::duration<double>(end_time - start_time).count();

        if (config_.check_memory_leaks) {
            result.memory_stats = leak_detector.Check();
        }

        result.error_messages = errors.GetErrors();
        result.errors_count = errors.GetErrorCount();
        result.passed = (result.errors_count == 0 && !result.memory_stats.leak_detected);

        return result;
    }

    StressTestResult RunConcurrent(const std::string& name, TestFunc func) {
        StressTestResult result;
        result.name = name;
        result.threads_used = config_.num_threads;

        MemoryLeakDetector leak_detector;
        ErrorCollector errors;

        std::atomic<size_t> completed_iterations(0);
        std::vector<std::thread> threads;

        auto start_time = std::chrono::high_resolution_clock::now();

        size_t iterations_per_thread = config_.num_iterations / config_.num_threads;

        for (size_t t = 0; t < config_.num_threads; ++t) {
            threads.emplace_back([&, t]() {
                for (size_t i = 0; i < iterations_per_thread; ++i) {
                    try {
                        func();
                        completed_iterations++;
                    } catch (const std::exception& e) {
                        errors.AddError(std::string("Thread ") + std::to_string(t) +
                                      ", Iteration " + std::to_string(i) + ": " + e.what());
                    } catch (...) {
                        errors.AddError(std::string("Thread ") + std::to_string(t) +
                                      ", Iteration " + std::to_string(i) +
                                      ": Unknown exception");
                    }
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        result.duration_seconds = std::chrono::duration<double>(end_time - start_time).count();

        result.iterations_completed = completed_iterations.load();

        if (config_.check_memory_leaks) {
            result.memory_stats = leak_detector.Check();
        }

        result.error_messages = errors.GetErrors();
        result.errors_count = errors.GetErrorCount();
        result.passed = (result.errors_count == 0 && !result.memory_stats.leak_detected);

        return result;
    }

    StressTestResult RunDuration(const std::string& name, TestFunc func) {
        StressTestResult result;
        result.name = name;
        result.threads_used = 1;

        MemoryLeakDetector leak_detector;
        ErrorCollector errors;

        auto start_time = std::chrono::high_resolution_clock::now();
        auto end_target = start_time + std::chrono::duration<double>(config_.duration_seconds);

        size_t iteration = 0;
        while (std::chrono::high_resolution_clock::now() < end_target) {
            try {
                func();
                result.iterations_completed++;
            } catch (const std::exception& e) {
                errors.AddError(std::string("Iteration ") + std::to_string(iteration) +
                              ": " + e.what());
            } catch (...) {
                errors.AddError(std::string("Iteration ") + std::to_string(iteration) +
                              ": Unknown exception");
            }
            iteration++;
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        result.duration_seconds = std::chrono::duration<double>(end_time - start_time).count();

        if (config_.check_memory_leaks) {
            result.memory_stats = leak_detector.Check();
        }

        result.error_messages = errors.GetErrors();
        result.errors_count = errors.GetErrorCount();
        result.passed = (result.errors_count == 0 && !result.memory_stats.leak_detected);

        return result;
    }

    void PrintResult(const StressTestResult& result) const {
        std::cout << "\n";
        std::cout << "Stress Test: " << result.name << "\n";
        std::cout << std::string(60, '=') << "\n";

        if (result.passed) {
            std::cout << "Status:      \033[32mPASSED\033[0m\n";
        } else {
            std::cout << "Status:      \033[31mFAILED\033[0m\n";
        }

        std::cout << "Iterations:  " << result.iterations_completed;
        if (config_.num_iterations > 0) {
            std::cout << " / " << config_.num_iterations;
        }
        std::cout << "\n";

        std::cout << "Threads:     " << result.threads_used << "\n";
        std::cout << "Duration:    " << result.duration_seconds << " s\n";

        if (result.iterations_completed > 0) {
            double throughput = result.iterations_completed / result.duration_seconds;
            std::cout << "Throughput:  " << throughput << " iter/s\n";
        }

        if (result.errors_count > 0) {
            std::cout << "\n\033[31mErrors: " << result.errors_count << "\033[0m\n";
            size_t max_errors_to_show = 5;
            for (size_t i = 0; i < std::min(result.error_messages.size(), max_errors_to_show); ++i) {
                std::cout << "  " << result.error_messages[i] << "\n";
            }
            if (result.error_messages.size() > max_errors_to_show) {
                std::cout << "  ... and " << (result.error_messages.size() - max_errors_to_show)
                          << " more errors\n";
            }
        }

        if (config_.check_memory_leaks) {
            std::cout << "\nMemory:\n";
            std::cout << "Initial:     "
                      << MemoryLeakDetector::FormatBytes(result.memory_stats.initial_rss) << "\n";
            std::cout << "Final:       "
                      << MemoryLeakDetector::FormatBytes(result.memory_stats.final_rss) << "\n";
            std::cout << "Peak:        "
                      << MemoryLeakDetector::FormatBytes(result.memory_stats.peak_rss) << "\n";

            if (result.memory_stats.leak_detected) {
                std::cout << "\033[31mLeak:        "
                          << MemoryLeakDetector::FormatBytes(result.memory_stats.leaked_bytes)
                          << "\033[0m\n";
            }
        }

        std::cout << std::string(60, '=') << "\n";
    }

private:
    StressTestConfig config_;
};

// Large data generator
template<typename T>
class LargeDataGenerator {
public:
    static std::vector<T> Generate(size_t size, T min_val = T(0), T max_val = T(1)) {
        std::vector<T> data(size);
        for (size_t i = 0; i < size; ++i) {
            data[i] = min_val + static_cast<T>(i) * (max_val - min_val) / static_cast<T>(size);
        }
        return data;
    }

    static std::vector<T> GenerateRandom(size_t size, T min_val = T(0), T max_val = T(1)) {
        std::vector<T> data(size);
        for (size_t i = 0; i < size; ++i) {
            T random_val = static_cast<T>(rand()) / static_cast<T>(RAND_MAX);
            data[i] = min_val + random_val * (max_val - min_val);
        }
        return data;
    }
};

} // namespace stress
} // namespace hala

// Stress test macros
#define STRESS_TEST(name) \
    static void stress_test_##name(); \
    namespace { \
    struct stress_test_##name##_runner { \
        stress_test_##name##_runner() { \
            std::cout << "\nRunning stress test: " #name "\n"; \
            stress_test_##name(); \
        } \
    }; \
    } \
    static void stress_test_##name()

#endif // HALA_STRESS_TEST_HPP
