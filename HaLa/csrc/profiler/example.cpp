#include <iostream>
#include <chrono>
#include <thread>
#include <vector>
#include "../profiler.hpp"

// 示例函数：矩阵乘法
void matrix_multiply(int size) {
    std::vector<std::vector<double>> a(size, std::vector<double>(size, 1.0));
    std::vector<std::vector<double>> b(size, std::vector<double>(size, 2.0));
    std::vector<std::vector<double>> c(size, std::vector<double>(size, 0.0));

    for (int i = 0; i < size; i++) {
        for (int j = 0; j < size; j++) {
            for (int k = 0; k < size; k++) {
                c[i][j] += a[i][k] * b[k][j];
            }
        }
    }
}

// 示例函数：计算密集型
void compute_intensive() {
    double sum = 0.0;
    for (int i = 0; i < 10000000; i++) {
        sum += std::sin(i) * std::cos(i);
    }
}

// 示例函数：内存密集型
void memory_intensive() {
    std::vector<int*> allocations;

    for (int i = 0; i < 1000; i++) {
        int* ptr = new int[1024];
        allocations.push_back(ptr);
    }

    for (auto ptr : allocations) {
        delete[] ptr;
    }
}

int main() {
    using namespace hala::profiler;

    std::cout << "=== HaLa Profiler Example ===" << std::endl << std::endl;

    // 1. CPU性能分析示例
    std::cout << "1. CPU Profiling Example" << std::endl;
    {
        CPUProfiler cpu_profiler;

        // 启动性能分析
        cpu_profiler.start(SamplingMode::TIME_BASED, 1000);

        // 添加性能计数器
        cpu_profiler.add_counter(EventType::CPU_CYCLES);
        cpu_profiler.add_counter(EventType::CACHE_MISSES);

        // 分析函数
        {
            PROFILE_FUNCTION(cpu_profiler);
            matrix_multiply(100);
        }

        {
            PROFILE_SCOPE(cpu_profiler, "compute_intensive");
            compute_intensive();
        }

        // 停止分析
        cpu_profiler.stop();

        // 获取热点
        auto hotspots = cpu_profiler.get_hotspots(5);
        std::cout << "Top Hotspots:" << std::endl;
        for (const auto& hotspot : hotspots) {
            std::cout << "  " << hotspot.function_name
                      << ": " << hotspot.cpu_percentage << "%" << std::endl;
        }

        // 生成报告
        auto report = cpu_profiler.generate_report();
        std::cout << "Total duration: "
                  << report.total_duration.count() / 1e6 << " ms" << std::endl;
    }
    std::cout << std::endl;

    // 2. 内存分析示例
    std::cout << "2. Memory Profiling Example" << std::endl;
    {
        MemoryProfiler mem_profiler;

        // 启动分析
        mem_profiler.start();
        mem_profiler.enable_stack_trace(false); // 禁用栈跟踪以提高性能

        // 分析内存使用
        memory_intensive();

        // 停止分析
        mem_profiler.stop();

        // 获取统计
        auto stats = mem_profiler.get_stats();
        std::cout << "Total allocated: " << stats.total_allocated / 1024 << " KB" << std::endl;
        std::cout << "Peak usage: " << stats.peak_usage / 1024 << " KB" << std::endl;
        std::cout << "Allocation count: " << stats.allocation_count << std::endl;

        // 检测泄漏
        auto leaks = mem_profiler.detect_leaks();
        if (!leaks.empty()) {
            std::cout << "WARNING: " << leaks.size() << " memory leaks detected!" << std::endl;
        } else {
            std::cout << "No memory leaks detected." << std::endl;
        }
    }
    std::cout << std::endl;

    // 3. GPU性能分析示例
    std::cout << "3. GPU Profiling Example" << std::endl;
    {
        GPUProfiler gpu_profiler;

        if (gpu_profiler.initialize()) {
            gpu_profiler.start();

            // 获取设备信息
            auto devices = gpu_profiler.get_device_info();
            std::cout << "Found " << devices.size() << " GPU(s)" << std::endl;

            for (const auto& device : devices) {
                std::cout << "  Device: " << device.name << std::endl;
                std::cout << "  Memory: " << device.total_memory / (1024*1024*1024) << " GB" << std::endl;
            }

            // 获取指标
            auto metrics = gpu_profiler.get_metrics();
            for (const auto& metric : metrics) {
                std::cout << "  Utilization: " << metric.utilization << "%" << std::endl;
                std::cout << "  Temperature: " << metric.temperature << " °C" << std::endl;
            }

            gpu_profiler.stop();
        } else {
            std::cout << "GPU profiler not available (no GPU or NVML not found)" << std::endl;
        }
    }
    std::cout << std::endl;

    // 4. 自动调优示例
    std::cout << "4. Auto-Tuning Example" << std::endl;
    {
        AutoTuner tuner;

        // 设置调优目标
        tuner.set_objective(TuningObjective::MINIMIZE_TIME);
        tuner.set_search_strategy(SearchStrategy::RANDOM_SEARCH);

        // 添加参数
        tuner.add_parameter("matrix_size", 50, 200, 50);

        // 设置评估函数
        tuner.set_evaluation_function([](const TuningParameters& params) {
            auto start = std::chrono::high_resolution_clock::now();

            // 使用参数运行代码
            int size = params.thread_count; // 使用thread_count作为matrix_size
            matrix_multiply(size);

            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);

            return static_cast<double>(duration.count());
        });

        // 运行调优（少量迭代用于演示）
        std::cout << "Running auto-tuning (10 iterations)..." << std::endl;
        auto result = tuner.run(10);

        std::cout << "Best performance score: " << result.performance_score / 1e6 << " ms" << std::endl;
    }
    std::cout << std::endl;

    // 5. 完整报告生成
    std::cout << "5. Generating Full Report" << std::endl;
    {
        auto& prof = profiler();

        // 启动所有分析器
        prof.start_all();

        // 运行一些代码
        {
            PROFILE_FUNCTION(prof.cpu());
            matrix_multiply(100);
            compute_intensive();
        }

        // 停止分析
        prof.stop_all();

        // 生成并保存报告
        if (prof.save_report("performance_report.html", "html")) {
            std::cout << "Performance report saved to: performance_report.html" << std::endl;
        }

        if (prof.save_report("performance_report.json", "json")) {
            std::cout << "Performance report saved to: performance_report.json" << std::endl;
        }
    }
    std::cout << std::endl;

    // 6. 可视化示例
    std::cout << "6. Visualization Example" << std::endl;
    {
        Visualizer viz;

        // 创建示例报告
        PerformanceReport report;
        report.total_duration = std::chrono::milliseconds(1000);

        // 添加热点
        Hotspot hotspot1;
        hotspot1.function_name = "matrix_multiply";
        hotspot1.file_name = "example.cpp";
        hotspot1.line_number = 10;
        hotspot1.cpu_percentage = 65.5;
        hotspot1.sample_count = 655;
        report.hotspots.push_back(hotspot1);

        Hotspot hotspot2;
        hotspot2.function_name = "compute_intensive";
        hotspot2.file_name = "example.cpp";
        hotspot2.line_number = 25;
        hotspot2.cpu_percentage = 30.2;
        hotspot2.sample_count = 302;
        report.hotspots.push_back(hotspot2);

        // 生成热点报告
        std::string hotspot_html = viz.generate_hotspot_report(report.hotspots, "html");
        if (viz.save_to_file(hotspot_html, "hotspots.html")) {
            std::cout << "Hotspot report saved to: hotspots.html" << std::endl;
        }

        // 导出JSON
        std::string json = viz.export_to_json(report);
        if (viz.save_to_file(json, "report.json")) {
            std::cout << "JSON report saved to: report.json" << std::endl;
        }
    }
    std::cout << std::endl;

    std::cout << "=== Example Complete ===" << std::endl;
    std::cout << "Check the generated HTML and JSON files for detailed reports." << std::endl;

    return 0;
}
