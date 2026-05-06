/**
 * example_stress_test.cpp - Example using the stress test framework
 *
 * Demonstrates:
 * - Iteration-based stress testing
 * - Concurrent stress testing
 * - Duration-based stress testing
 * - Memory leak detection
 */
#include "hala_stress_test.hpp"
#include <vector>
#include <cmath>

// Simple stress test
void SimpleStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 10000;
    config.check_memory_leaks = true;
    config.verbose = false;

    runner.SetConfig(config);

    auto result = runner.RunIterations("VectorOperations", []() {
        std::vector<double> vec(100);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = std::sin(static_cast<double>(i));
        }
    });

    runner.PrintResult(result);
}

// Concurrent stress test
void ConcurrentStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 10000;
    config.num_threads = 4;
    config.check_memory_leaks = true;

    runner.SetConfig(config);

    auto result = runner.RunConcurrent("ConcurrentComputation", []() {
        double sum = 0.0;
        for (int i = 0; i < 100; ++i) {
            sum += std::sqrt(static_cast<double>(i + 1));
        }
    });

    runner.PrintResult(result);
}

// Duration-based stress test
void DurationStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.duration_seconds = 2.0;  // Run for 2 seconds
    config.check_memory_leaks = true;

    runner.SetConfig(config);

    auto result = runner.RunDuration("TimedTest", []() {
        std::vector<int> vec(1000);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = i * 2;
        }
    });

    runner.PrintResult(result);
}

// Large data stress test
void LargeDataStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 100;
    config.data_size = 100000;  // Large data size
    config.check_memory_leaks = true;

    runner.SetConfig(config);

    auto result = runner.RunIterations("LargeDataProcessing", [&config]() {
        auto data = hala::stress::LargeDataGenerator<double>::Generate(
            config.data_size, 0.0, 1.0);

        double sum = 0.0;
        for (const auto& val : data) {
            sum += val;
        }
    });

    runner.PrintResult(result);
}

// Memory allocation stress test
void MemoryStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 1000;
    config.check_memory_leaks = true;

    runner.SetConfig(config);

    auto result = runner.RunIterations("MemoryAllocation", []() {
        // Allocate and deallocate memory
        std::vector<double> vec1(1000);
        std::vector<double> vec2(2000);
        std::vector<double> vec3(3000);

        for (size_t i = 0; i < vec1.size(); ++i) {
            vec1[i] = static_cast<double>(i);
        }
    });

    runner.PrintResult(result);
}

// Error handling stress test
void ErrorHandlingStressTest() {
    hala::stress::StressTestRunner runner;
    hala::stress::StressTestConfig config;

    config.num_iterations = 100;
    config.check_memory_leaks = false;

    runner.SetConfig(config);

    int error_count = 0;
    auto result = runner.RunIterations("ErrorHandling", [&error_count]() {
        // Simulate occasional errors
        if (error_count++ % 10 == 0) {
            throw std::runtime_error("Simulated error");
        }

        std::vector<int> vec(100);
        for (size_t i = 0; i < vec.size(); ++i) {
            vec[i] = i;
        }
    });

    runner.PrintResult(result);
}

int main() {
    std::cout << "\n========================================\n";
    std::cout << "  HaLa Stress Test Suite\n";
    std::cout << "========================================\n";

    std::cout << "\n--- Simple Stress Test ---\n";
    SimpleStressTest();

    std::cout << "\n--- Concurrent Stress Test ---\n";
    ConcurrentStressTest();

    std::cout << "\n--- Duration-Based Stress Test ---\n";
    DurationStressTest();

    std::cout << "\n--- Large Data Stress Test ---\n";
    LargeDataStressTest();

    std::cout << "\n--- Memory Stress Test ---\n";
    MemoryStressTest();

    std::cout << "\n--- Error Handling Stress Test ---\n";
    ErrorHandlingStressTest();

    return 0;
}
