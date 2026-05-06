#include <iostream>
#include <cassert>
#include "../profiler.hpp"

using namespace hala::profiler;

// 测试函数
void test_function_1() {
    volatile double sum = 0.0;
    for (int i = 0; i < 1000000; i++) {
        sum += i * 0.5;
    }
}

void test_function_2() {
    volatile double sum = 0.0;
    for (int i = 0; i < 500000; i++) {
        sum += i * i;
    }
}

void test_cpu_profiler() {
    std::cout << "Testing CPU Profiler..." << std::endl;

    CPUProfiler profiler;
    profiler.start(SamplingMode::TIME_BASED, 1000);

    {
        PROFILE_FUNCTION(profiler);
        test_function_1();
    }

    {
        PROFILE_SCOPE(profiler, "test_function_2");
        test_function_2();
    }

    profiler.stop();

    auto report = profiler.generate_report();
    assert(report.total_duration.count() > 0);

    auto hotspots = profiler.get_hotspots(5);
    std::cout << "  Found " << hotspots.size() << " hotspots" << std::endl;

    std::cout << "  CPU Profiler: PASSED" << std::endl;
}

void test_memory_profiler() {
    std::cout << "Testing Memory Profiler..." << std::endl;

    MemoryProfiler profiler;
    profiler.start();

    // 模拟内存分配
    void* ptr1 = malloc(1024);
    profiler.record_allocation(ptr1, 1024, "malloc");

    void* ptr2 = malloc(2048);
    profiler.record_allocation(ptr2, 2048, "malloc");

    profiler.record_deallocation(ptr1);
    free(ptr1);

    profiler.record_deallocation(ptr2);
    free(ptr2);

    profiler.stop();

    auto stats = profiler.get_stats();
    assert(stats.total_allocated >= 3072);
    assert(stats.allocation_count >= 2);

    std::cout << "  Total allocated: " << stats.total_allocated << " bytes" << std::endl;
    std::cout << "  Memory Profiler: PASSED" << std::endl;
}

void test_gpu_profiler() {
    std::cout << "Testing GPU Profiler..." << std::endl;

    GPUProfiler profiler;

    if (profiler.initialize()) {
        profiler.start();

        auto devices = profiler.get_device_info();
        std::cout << "  Found " << devices.size() << " GPU(s)" << std::endl;

        profiler.stop();
        std::cout << "  GPU Profiler: PASSED" << std::endl;
    } else {
        std::cout << "  GPU Profiler: SKIPPED (no GPU available)" << std::endl;
    }
}

void test_visualizer() {
    std::cout << "Testing Visualizer..." << std::endl;

    Visualizer viz;

    // 创建测试报告
    PerformanceReport report;
    report.total_duration = std::chrono::milliseconds(1000);

    Hotspot hotspot;
    hotspot.function_name = "test_function";
    hotspot.file_name = "test.cpp";
    hotspot.line_number = 10;
    hotspot.cpu_percentage = 50.0;
    hotspot.sample_count = 500;
    report.hotspots.push_back(hotspot);

    // 生成报告
    std::string html = viz.generate_hotspot_report(report.hotspots, "html");
    assert(!html.empty());

    std::string json = viz.export_to_json(report);
    assert(!json.empty());

    std::cout << "  Generated HTML report: " << html.length() << " bytes" << std::endl;
    std::cout << "  Generated JSON report: " << json.length() << " bytes" << std::endl;
    std::cout << "  Visualizer: PASSED" << std::endl;
}

void test_auto_tuner() {
    std::cout << "Testing Auto Tuner..." << std::endl;

    AutoTuner tuner;

    tuner.set_objective(TuningObjective::MINIMIZE_TIME);
    tuner.set_search_strategy(SearchStrategy::RANDOM_SEARCH);

    tuner.add_parameter("thread_count", 1, 4, 1);

    int eval_count = 0;
    tuner.set_evaluation_function([&eval_count](const TuningParameters& params) {
        eval_count++;
        return static_cast<double>(params.thread_count * 100);
    });

    auto result = tuner.run(5);
    assert(eval_count == 5);
    assert(result.performance_score > 0);

    std::cout << "  Evaluated " << eval_count << " configurations" << std::endl;
    std::cout << "  Best score: " << result.performance_score << std::endl;
    std::cout << "  Auto Tuner: PASSED" << std::endl;
}

void test_profiler_integration() {
    std::cout << "Testing Profiler Integration..." << std::endl;

    auto& prof = profiler();

    prof.start_all();

    {
        PROFILE_FUNCTION(prof.cpu());
        test_function_1();
    }

    prof.stop_all();

    auto report = prof.generate_full_report();
    assert(report.total_duration.count() > 0);

    std::cout << "  Total duration: " << report.total_duration.count() / 1e6 << " ms" << std::endl;
    std::cout << "  Profiler Integration: PASSED" << std::endl;
}

int main() {
    std::cout << "=== HaLa Profiler Test Suite ===" << std::endl << std::endl;

    try {
        test_cpu_profiler();
        std::cout << std::endl;

        test_memory_profiler();
        std::cout << std::endl;

        test_gpu_profiler();
        std::cout << std::endl;

        test_visualizer();
        std::cout << std::endl;

        test_auto_tuner();
        std::cout << std::endl;

        test_profiler_integration();
        std::cout << std::endl;

        std::cout << "=== All Tests PASSED ===" << std::endl;
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
}
