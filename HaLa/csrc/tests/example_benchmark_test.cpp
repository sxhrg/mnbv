/**
 * example_benchmark_test.cpp - Example using the benchmark framework
 *
 * Demonstrates:
 * - Basic benchmarking
 * - Performance measurement
 * - Memory tracking
 * - Benchmark comparison
 */
#include "hala_benchmark.hpp"
#include <vector>
#include <algorithm>
#include <cmath>

// Simple computation benchmark
BENCHMARK(VectorSum) {
    std::vector<double> vec(1000);
    for (size_t i = 0; i < vec.size(); ++i) {
        vec[i] = static_cast<double>(i);
    }

    double sum = 0.0;
    for (double val : vec) {
        sum += val;
    }
}

// Memory allocation benchmark
BENCHMARK(VectorAllocation) {
    std::vector<int> vec(10000);
    for (size_t i = 0; i < vec.size(); ++i) {
        vec[i] = i;
    }
}

// Sorting benchmark
BENCHMARK(VectorSort) {
    std::vector<int> vec(1000);
    for (size_t i = 0; i < vec.size(); ++i) {
        vec[i] = 1000 - i;
    }
    std::sort(vec.begin(), vec.end());
}

// Mathematical computation benchmark
BENCHMARK(SinComputation) {
    double result = 0.0;
    for (int i = 0; i < 1000; ++i) {
        result += std::sin(static_cast<double>(i) * 0.01);
    }
}

BENCHMARK(SqrtComputation) {
    double result = 0.0;
    for (int i = 1; i <= 1000; ++i) {
        result += std::sqrt(static_cast<double>(i));
    }
}

// String operations benchmark
BENCHMARK(StringConcatenation) {
    std::string result;
    for (int i = 0; i < 100; ++i) {
        result += "test";
    }
}

// Custom benchmark with configuration
void CustomBenchmark() {
    hala::benchmark::BenchmarkRunner runner;
    hala::benchmark::BenchmarkConfig config;

    // Configure benchmark
    config.min_iterations = 100;
    config.max_iterations = 10000;
    config.warmup_iterations = 5;
    config.min_time_seconds = 1.0;
    config.track_memory = true;

    runner.SetConfig(config);

    // Run benchmark
    auto result = runner.Run("CustomVectorOps", []() {
        std::vector<double> vec(5000);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = std::sin(static_cast<double>(i));
        }
        std::sort(vec.begin(), vec.end());
    });

    runner.PrintResult(result);
}

// Benchmark comparison example
void BenchmarkComparison() {
    hala::benchmark::BenchmarkRunner runner;

    // Baseline: naive sum
    auto baseline = runner.Run("NaiveSum", []() {
        std::vector<double> vec(10000);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = static_cast<double>(i);
        }
        double sum = 0.0;
        for (size_t i = 0; i < vec.size(); ++i) {
            sum += vec[i];
        }
    });

    // Optimized: iterator-based sum
    auto optimized = runner.Run("IteratorSum", []() {
        std::vector<double> vec(10000);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = static_cast<double>(i);
        }
        double sum = 0.0;
        for (auto it = vec.begin(); it != vec.end(); ++it) {
            sum += *it;
        }
    });

    // Compare results
    runner.CompareResults(baseline, optimized);
}

int main() {
    std::cout << "\n=== Running Standard Benchmarks ===\n";
    RUN_ALL_BENCHMARKS();

    std::cout << "\n=== Running Custom Benchmark ===\n";
    CustomBenchmark();

    std::cout << "\n=== Running Benchmark Comparison ===\n";
    BenchmarkComparison();

    return 0;
}
